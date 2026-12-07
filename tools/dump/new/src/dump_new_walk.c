#include <string.h>

#include "tools/dump/new/dump_new.h"

typedef struct walker {
    const evreplay *replay;
    const ev_application *application;
    dump_new_visit_fn visit;
    void *context;
} walker;

static bool copy_part(char *into, size_t *used, const char *part) {
    size_t length = strlen(part);
    if (*used + length >= DUMP_NEW_QUALIFIED_BYTES) return false;
    memcpy(into + *used, part, length);
    *used += length;
    into[*used] = '\0';
    return true;
}

static bool qualify(const ev_application *application, const evplan_instance *instance, dump_new_selector *selector) {
    size_t used = 0;
    selector->qualified[0] = '\0';
    if (instance->subsystem != EVPLAN_NONE) {
        const ev_system *system = application->systems[instance->system];
        if (!copy_part(selector->qualified, &used, system->subsystems[instance->subsystem].name)) return false;
        if (!copy_part(selector->qualified, &used, "/")) return false;
    }
    return copy_part(selector->qualified, &used, selector->declared->name);
}

static bool visit_selector(const walker *walk, const evplan_instance *instance, dump_new_selector *selector) {
    selector->declared = &instance->module->selectors[selector->position];
    if (!qualify(walk->application, instance, selector)) return false;
    return walk->visit(walk->context, selector);
}

static uint16_t selectors_of(const evplan_instance *instance) {
    uint16_t count = instance->module == NULL ? 0 : instance->module->selector_count;
    return count < EV_MAX_SELECTORS ? count : EV_MAX_SELECTORS;
}

static bool walk_instance(const walker *walk, uint16_t system, uint16_t number) {
    const evplan_instance *instance = evplan_instance_at(&walk->replay->plan, system, number);
    dump_new_selector selector;
    memset(&selector, 0, sizeof selector);
    selector.system = system;
    selector.number = number;
    selector.instance = instance;
    for (uint16_t position = 0; instance != NULL && position < selectors_of(instance); position++) {
        selector.position = position;
        if (!visit_selector(walk, instance, &selector)) return false;
    }
    return instance != NULL;
}

bool dump_new_walk(const evreplay *replay, const ev_application *application, dump_new_visit_fn visit, void *context) {
    walker walk = {replay, application, visit, context};
    if (replay == NULL || application == NULL || visit == NULL || !replay->plan.built) return false;
    for (uint16_t system = 0; system < evplan_system_count(&replay->plan); system++) {
        for (uint16_t number = 0; number < evplan_instance_count(&replay->plan, system); number++) {
            if (!walk_instance(&walk, system, number)) return false;
        }
    }
    return true;
}
