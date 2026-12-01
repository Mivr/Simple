#include "systems/club/staff/contracts/src/contracts_internal.h"

typedef struct {
    contracts_finding_t *out;
    size_t cap;
    size_t count;
} collect_t;

bool contracts_finding_before(const contracts_finding_t *left, const contracts_finding_t *right) {
    if (left->night != right->night) return left->night < right->night;
    if (left->person != right->person) return left->person < right->person;
    if (left->rule != right->rule) return left->rule < right->rule;
    if (left->event_first != right->event_first) return left->event_first < right->event_first;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return left->value < right->value;
}

static void collect(void *context, const contracts_finding_t *finding) {
    collect_t *collect = context;
    size_t place = collect->count < collect->cap ? collect->count : collect->cap;
    while (place > 0 && contracts_finding_before(finding, &collect->out[place - 1])) {
        if (place < collect->cap) collect->out[place] = collect->out[place - 1];
        place--;
    }
    if (place < collect->cap) collect->out[place] = *finding;
    collect->count++;
}

void contracts_walk(const contracts_walk_t *walk) {
    uint32_t person = contracts_next_person(walk->source.shifts, 0);
    while (person != 0) {
        contracts_walk_shifts(walk, person);
        contracts_walk_weeks(walk, person);
        person = contracts_next_person(walk->source.shifts, person);
    }
    contracts_walk_periods(walk);
    contracts_walk_months(walk);
}

static bool range_ok(int32_t from_day, int32_t to_day) {
    return contracts_day_ok(from_day) && contracts_day_ok(to_day) && from_day <= to_day;
}

size_t contracts_findings(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                          const people_slice_t *people, int32_t from_day, int32_t to_day, contracts_finding_t *out,
                          size_t cap, size_t *matched) {
    collect_t found = {out, cap, 0};
    contracts_walk_t walk;
    if (matched != NULL) *matched = 0;
    if (slice == NULL || shifts == NULL || cal == NULL || people == NULL || !range_ok(from_day, to_day)) return 0;
    if (out == NULL && cap != 0) return 0;
    walk.slice = slice;
    walk.source.shifts = shifts;
    walk.source.cal = cal;
    walk.from_day = from_day;
    walk.to_day = to_day;
    walk.blocking_only = false;
    walk.visit = collect;
    walk.context = &found;
    contracts_walk(&walk);
    if (matched != NULL) *matched = found.count;
    return found.count < cap ? found.count : cap;
}
