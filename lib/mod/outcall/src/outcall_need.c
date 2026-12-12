#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/outcall/src/outcall_glue.h"
#include "lib/mod/outcall/src/outcall_rules.h"

static const uint32_t no_need = UINT32_MAX;

static uint32_t least(uint32_t first, uint32_t second) {
    return first < second ? first : second;
}

static uint32_t count_wait(uint32_t left_s, uint8_t fresh) {
    return fresh != 0u && left_s > 0u ? 1u : left_s;
}

static uint32_t flying_least(const outcall_calls *calls) {
    uint32_t count = outcall_count(calls);
    uint32_t found = no_need;
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (slot->phase != OUTCALL_PHASE_FLYING || slot->repeat != 0u) continue;
        found = least(found, slot->fresh != 0u || slot->lost_left_s < 1u ? 1u : slot->lost_left_s);
    }
    return found;
}

static uint32_t service_wait(const outcall_calls *calls, uint16_t service) {
    const outcall_service *hold = &calls->services[service - 1u];
    uint32_t index = 0;
    uint32_t held;
    uint32_t slot_held = 0;
    if (outcall_service_flying(calls, service) || !outcall_next_to_go(calls, service, &index)) return no_need;
    held = count_wait(hold->hold_left_s, hold->fresh);
    if (calls->slots[index].repeat != 0u) slot_held = count_wait(calls->slots[index].hold_s, calls->slots[index].fresh);
    return held > slot_held ? held : slot_held;
}

static uint32_t held_least(const outcall_calls *calls, bool *ready) {
    uint32_t found = no_need;
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        uint32_t wait = service_wait(calls, service);
        if (wait == 0u) *ready = true;
        else found = least(found, wait);
    }
    return found;
}

clockwake_need outcall_need(const outcall_calls *calls, int64_t time_us) {
    clockwake_need need = {.seconds = 0, .data_time = false};
    clockwake_need ready_need = {.seconds = 1, .data_time = false};
    bool ready = false;
    uint32_t wait;
    if (calls == NULL) return need;
    wait = least(flying_least(calls), held_least(calls, &ready));
    if (wait != no_need) need.seconds = wait;
    if (!ready) return need;
    if (time_us == INT64_MIN) ready_need = (clockwake_need){.seconds = CLOCKWAKE_UNKNOWN_S, .data_time = true};
    return clockwake_least(need, ready_need);
}
