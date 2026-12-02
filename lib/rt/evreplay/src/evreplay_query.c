#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/src/evreplay_internal.h"

static bool usable(const evreplay *replay) {
    return replay != NULL && replay->plan.built && replay->report.result == EVREPLAY_SAME;
}

uint64_t evreplay_next_seq(const evreplay *replay, uint16_t system) {
    if (!usable(replay) || system >= evreplay_systems(replay)) return 0;
    return replay->next_seq[system];
}

uint16_t evreplay_selector(const evreplay *replay, uint16_t system, const char *name) {
    if (!usable(replay)) return EVPLAN_NONE;
    return evplan_selector_named(&replay->plan, system, name);
}

const void *evreplay_state(const evreplay *replay, uint16_t system, uint16_t selector, uint32_t *bytes) {
    if (bytes != NULL) *bytes = 0;
    if (!usable(replay)) return NULL;
    return evplan_state(&replay->plan, system, selector, bytes);
}
