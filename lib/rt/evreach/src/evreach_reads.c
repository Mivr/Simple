#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreach/src/evreach_internal.h"

typedef enum read_reach { READ_NOWHERE = 0, READ_OUTSIDE, READ_REACHED } read_reach;

typedef struct read_target {
    read_reach reach;
    uint32_t bytes;
} read_target;

static const ev_selector *selector_of_instance(const ev_instance *instance, const char *name) {
    const ev_module *module = instance->module;
    uint16_t selectors = evreach_selector_count(module);
    for (uint16_t selector = 0; selector < selectors; selector++) {
        if (evreach_same_name(module->selectors[selector].name, name)) return &module->selectors[selector];
    }
    return NULL;
}

static const ev_selector *selector_among(const ev_application *application, evwire_place place, const char *name) {
    for (place.instance = 0; place.instance < EV_MAX_INSTANCES; place.instance++) {
        const ev_instance *instance = evwire_instance(application, &place);
        const ev_selector *selector;
        if (instance == NULL) return NULL;
        selector = selector_of_instance(instance, name);
        if (selector != NULL) return selector;
    }
    return NULL;
}

static const ev_selector *selector_reached(const evreach_walk *walk, const char *name) {
    evwire_place place = walk->place;
    const ev_selector *selector = selector_among(walk->application, place, name);
    if (selector != NULL || place.subsystem == EVWIRE_NONE) return selector;
    place.subsystem = EVWIRE_NONE;
    return selector_among(walk->application, place, name);
}

static bool selector_elsewhere(const evreach_walk *walk, const char *name) {
    evwire_place place = walk->place;
    uint16_t subsystems = evreach_subsystem_count(evreach_system(walk->application, place.system));
    for (place.subsystem = 0; place.subsystem < subsystems; place.subsystem++) {
        if (place.subsystem == walk->place.subsystem) continue;
        if (selector_among(walk->application, place, name) != NULL) return true;
    }
    return false;
}

static read_target target_of(const evreach_walk *walk, const ev_read *read) {
    read_target target = {.reach = READ_NOWHERE, .bytes = 0};
    const ev_selector *selector = selector_reached(walk, read->selector);
    if (selector != NULL) {
        target.reach = READ_REACHED;
        target.bytes = selector->bytes;
    } else if (selector_elsewhere(walk, read->selector)) {
        target.reach = READ_OUTSIDE;
    }
    return target;
}

static bool unknown_read(evreach_walk *walk, const ev_read *read, uint16_t index) {
    if (target_of(walk, read).reach != READ_NOWHERE) return false;
    return evreach_fail(walk, EVWIRE_UNKNOWN_SELECTOR, EVWIRE_NONE, index);
}

static bool outside_read(evreach_walk *walk, const ev_read *read, uint16_t index) {
    if (target_of(walk, read).reach != READ_OUTSIDE) return false;
    return evreach_fail(walk, EVWIRE_READ_OUTSIDE, EVWIRE_NONE, index);
}

static bool sized_read(evreach_walk *walk, const ev_read *read, uint16_t index) {
    read_target target = target_of(walk, read);
    evreach_detail detail = {.kind = EVWIRE_NONE, .other = index, .bytes = read->bytes, .limit = target.bytes};
    if (target.reach != READ_REACHED || target.bytes == read->bytes) return false;
    return evreach_fail_detail(walk, EVWIRE_READ_SIZE, &detail);
}

bool evreach_find_unknown_selector(evreach_walk *walk) {
    return evreach_each_read(walk, unknown_read);
}

bool evreach_find_read_outside(evreach_walk *walk) {
    return evreach_each_read(walk, outside_read);
}

bool evreach_find_read_size(evreach_walk *walk) {
    return evreach_each_read(walk, sized_read);
}
