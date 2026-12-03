#include <stdbool.h>

#include "systems/venue/staff/contracts/src/contracts_glue.h"

typedef struct {
    contracts_finding *out;
    size_t cap;
    size_t count;
} collect_state;

bool contracts_finding_before(const contracts_finding *left, const contracts_finding *right) {
    if (left->night != right->night) return left->night < right->night;
    if (left->person != right->person) return left->person < right->person;
    if (left->rule != right->rule) return left->rule < right->rule;
    if (left->event_first != right->event_first) return left->event_first < right->event_first;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return left->value < right->value;
}

static void collect(void *context, const contracts_finding *finding) {
    collect_state *state = context;
    size_t place = state->count < state->cap ? state->count : state->cap;
    while (place > 0 && contracts_finding_before(finding, &state->out[place - 1])) {
        if (place < state->cap) state->out[place] = state->out[place - 1];
        place--;
    }
    if (place < state->cap) state->out[place] = *finding;
    if (state->count < SIZE_MAX) state->count++;
}

void contracts_walk_all(const contracts_walk *walk) {
    const shifts_roster *roster = walk->world->reader->roster;
    uint32_t person = contracts_next_person(roster, 0);
    while (person != 0) {
        contracts_walk_shifts(walk, person);
        contracts_walk_weeks(walk, person);
        person = contracts_next_person(roster, person);
    }
    contracts_walk_periods(walk);
    contracts_walk_months(walk);
}

static bool range_ok(const contracts_range *range) {
    return contracts_day_ok(range->from_day) && contracts_day_ok(range->to_day) && range->from_day <= range->to_day;
}

bool contracts_world_ok(const contracts_world *world) {
    if (world == NULL || world->book == NULL || world->reader == NULL) return false;
    return world->reader->roster != NULL && world->reader->calendar != NULL;
}

size_t contracts_findings(const contracts_world *world, const contracts_range *range, contracts_found *found) {
    collect_state state = {.out = NULL, .cap = 0, .count = 0};
    contracts_walk walk = {.world = world, .visit = collect, .context = &state};
    if (found == NULL) return 0;
    found->matched = 0;
    if (!contracts_world_ok(world) || range == NULL || !range_ok(range)) return 0;
    if (found->items == NULL && found->cap != 0) return 0;
    state.out = found->items;
    state.cap = found->cap;
    walk.range = *range;
    contracts_walk_all(&walk);
    found->matched = state.count;
    return state.count < found->cap ? state.count : found->cap;
}
