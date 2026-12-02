#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evplan/src/evplan_internal.h"

static uint16_t selectors_of(const ev_module *module) {
    if (module == NULL) return 0;
    return evplan_listed(module->selectors, module->selector_count, EV_MAX_SELECTORS);
}

static uint16_t match_in(const evplan_instance *instance, const char *name, uint16_t *matches) {
    uint16_t found = EVPLAN_NONE;
    for (uint16_t selector = 0; selector < selectors_of(instance->module); selector++) {
        if (!evplan_same_name(instance->module->selectors[selector].name, name)) continue;
        if (*matches == 0) found = (uint16_t)(instance->first_selector + selector);
        *matches = (uint16_t)(*matches + 1u);
    }
    return found;
}

uint16_t evplan_selector_find(const evplan *plan, uint16_t system, const evplan_query *query, uint16_t *matches) {
    const evplan_system *layout = evplan_system_row(plan, system);
    uint16_t found = EVPLAN_NONE;
    *matches = 0;
    for (uint16_t number = 0; layout != NULL && number < layout->instance_count; number++) {
        const evplan_instance *instance = evplan_instance_row(plan, system, number);
        uint16_t first;
        if (instance == NULL || (!query->any_subsystem && instance->subsystem != query->subsystem)) continue;
        first = match_in(instance, query->name, matches);
        if (found == EVPLAN_NONE) found = first;
    }
    return found;
}

static const evplan_instance *owner_of(const evplan *plan, uint16_t system, uint16_t selector) {
    const evplan_system *layout = evplan_system_row(plan, system);
    for (uint16_t number = 0; layout != NULL && number < layout->instance_count; number++) {
        const evplan_instance *instance = evplan_instance_row(plan, system, number);
        if (instance == NULL || selector < instance->first_selector) continue;
        if (selector - instance->first_selector < selectors_of(instance->module)) return instance;
    }
    return NULL;
}

const void *evplan_part(const evplan *plan, uint16_t system, uint16_t selector, uint32_t *bytes) {
    const evplan_instance *instance = owner_of(plan, system, selector);
    const ev_selector *declared;
    *bytes = 0;
    if (instance == NULL || instance->state == NULL) return NULL;
    declared = &instance->module->selectors[selector - instance->first_selector];
    if ((uint64_t)declared->offset + declared->bytes > instance->module->state_bytes) return NULL;
    *bytes = declared->bytes;
    return (const unsigned char *)instance->state + declared->offset;
}

static size_t slash_at(const char *name) {
    for (size_t index = 0; index < EVPLAN_NAME_BYTES; index++) {
        if (name[index] == '/') return index;
        if (name[index] == '\0') return EVPLAN_NAME_BYTES;
    }
    return EVPLAN_NAME_BYTES;
}

static uint16_t subsystem_named(const ev_system *system, const char *name, size_t length) {
    uint16_t subsystems = system == NULL ? 0 : evplan_listed(system->subsystems, system->subsystem_count, EV_MAX_SUBSYSTEMS);
    for (uint16_t subsystem = 0; subsystem < subsystems; subsystem++) {
        const char *declared = system->subsystems[subsystem].name;
        if (declared != NULL && strncmp(declared, name, length) == 0 && declared[length] == '\0') return subsystem;
    }
    return EVPLAN_NONE;
}

uint16_t evplan_selector_named(const evplan *plan, uint16_t system, const char *name) {
    evplan_query query = {.name = name, .subsystem = EVPLAN_NONE, .any_subsystem = true};
    uint16_t matches = 0;
    uint16_t found;
    size_t slash;
    if (plan == NULL || !plan->built || name == NULL) return EVPLAN_NONE;
    slash = slash_at(name);
    if (slash < EVPLAN_NAME_BYTES) {
        query.subsystem = subsystem_named(evplan_system_decl(plan->application, system), name, slash);
        query.any_subsystem = false;
        query.name = name + slash + 1;
        if (query.subsystem == EVPLAN_NONE) return EVPLAN_NONE;
    }
    found = evplan_selector_find(plan, system, &query, &matches);
    return matches == 1 ? found : EVPLAN_NONE;
}

const void *evplan_state(const evplan *plan, uint16_t system, uint16_t selector, uint32_t *bytes) {
    uint32_t ignored = 0;
    uint32_t *size = bytes == NULL ? &ignored : bytes;
    *size = 0;
    if (plan == NULL || !plan->built) return NULL;
    return evplan_part(plan, system, selector, size);
}

static void clear_system(const evplan *plan, uint16_t system) {
    const evplan_system *layout = evplan_system_row(plan, system);
    for (uint16_t number = 0; layout != NULL && number < layout->instance_count; number++) {
        const evplan_instance *instance = evplan_instance_row(plan, system, number);
        uint32_t bytes = instance == NULL || instance->module == NULL ? 0 : instance->module->state_bytes;
        if (instance == NULL || instance->state == NULL || bytes == 0) continue;
        if (instance->initial == NULL) memset(instance->state, 0, bytes);
        else memmove(instance->state, instance->initial, bytes);
    }
}

void evplan_clear_states(const evplan *plan, uint16_t system) {
    if (plan == NULL || !plan->built) return;
    clear_system(plan, system);
}

void evplan_clear_all(const evplan *plan) {
    for (uint16_t system = 0; system < plan->system_count; system++) clear_system(plan, system);
}
