#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/rootserve/rootserve.h"

static const char INVALID[] = "the configuration value is invalid: ";

static uint8_t made(root_memory *memory, const root_setting *setting, const void *state, uint32_t *length) {
    root_setting_job job = {.store = &memory->store, .state = state, .payload = memory->setting_input,
                            .problem = memory->problem, .capacity = ROOT_SETTING_BYTES, .problem_bytes = ROOT_PROBLEM_BYTES};
    uint8_t verdict;
    memset(memory->setting_input, 0, sizeof memory->setting_input);
    memset(memory->problem, 0, sizeof memory->problem);
    verdict = setting->make(&job);
    memory->problem[ROOT_PROBLEM_BYTES - 1u] = '\0';
    *length = job.length;
    if (verdict == ROOT_SETTING_POST && job.length > ROOT_SETTING_BYTES) return ROOT_SETTING_REFUSED;
    return verdict <= ROOT_SETTING_REFUSED ? verdict : ROOT_SETTING_REFUSED;
}

static int32_t refused(const root_crew *crew) {
    return root_fail_on(crew, INVALID, core_str_from_cstr(crew->memory->problem));
}

int32_t root_settings_check(const root_crew *crew) {
    root_memory *memory = crew->memory;
    uint32_t length = 0;
    if (memory->setting_count > ROOT_SETTINGS || (memory->setting_count > 0 && memory->settings == NULL)) {
        return root_fail(crew, "the root configuration lists too many settings");
    }
    for (uint16_t index = 0; index < memory->setting_count; index++) {
        if (made(memory, &memory->settings[index], NULL, &length) == ROOT_SETTING_REFUSED) return refused(crew);
    }
    return ROOT_GOING;
}

static const void *state_of(root_memory *memory, const root_setting *setting) {
    uint16_t selector = evhost_selector(&memory->host, setting->system, setting->selector);
    uint32_t found = 0;
    const void *state;
    if (selector == EVHOST_NONE) return NULL;
    state = evhost_state(&memory->host, setting->system, selector, &found);
    return found == setting->state_bytes ? state : NULL;
}

static int32_t push_one(const root_crew *crew, uint16_t index) {
    root_memory *memory = crew->memory;
    const root_setting *setting = &memory->settings[index];
    const void *state = state_of(memory, setting);
    evhost_input input = {.system = setting->system, .kind = setting->kind, .payload = memory->setting_input};
    uint8_t verdict;
    if (state == NULL) return root_fail_on(crew, "the configuration state cannot be read: ", core_str_from_cstr(setting->selector));
    verdict = made(memory, setting, state, &input.len);
    if (verdict == ROOT_SETTING_REFUSED) return refused(crew);
    if (verdict == ROOT_SETTING_SAME) return ROOT_GOING;
    if (drv_inlet_push(&memory->setting_inlets[index], &input) == DRV_STOPPED) {
        return root_fail(crew, "the configuration could not be pushed");
    }
    return ROOT_GOING;
}

int32_t root_settings_push(const root_crew *crew) {
    root_memory *memory = crew->memory;
    int32_t code = ROOT_GOING;
    for (uint16_t index = 0; index < ROOT_SETTINGS; index++) {
        memory->setting_inlets[index] =
            (drv_inlet){.host = &memory->host, .bytes = memory->setting_held[index], .capacity = ROOT_SETTING_BYTES};
    }
    for (uint16_t index = 0; index < memory->setting_count && index < ROOT_SETTINGS; index++) {
        if (code == ROOT_GOING) code = push_one(crew, index);
    }
    return code;
}

bool root_settings_retry(root_memory *memory) {
    for (uint16_t index = 0; index < ROOT_SETTINGS; index++) {
        if (memory->setting_inlets[index].host == NULL) continue;
        if (drv_inlet_retry(&memory->setting_inlets[index]) == DRV_STOPPED) return false;
    }
    return true;
}

bool root_settings_holding(const root_memory *memory) {
    for (uint16_t index = 0; index < ROOT_SETTINGS; index++) {
        if (drv_inlet_holding(&memory->setting_inlets[index])) return true;
    }
    return false;
}

uint32_t root_settings_stop_cause(const root_memory *memory) {
    for (uint16_t index = 0; index < ROOT_SETTINGS; index++) {
        uint8_t result = memory->setting_inlets[index].last_rc;
        if (result != EVHOST_OK && result != EVHOST_FULL) return result;
    }
    return EVHOST_OK;
}
