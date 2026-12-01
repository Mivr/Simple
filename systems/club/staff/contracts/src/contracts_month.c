#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/src/contracts_internal.h"

typedef struct {
    const contracts_source_t *source;
    int64_t from_utc;
    int64_t to_utc;
} window_t;

static bool global_before(const contracts_item_t *left, const contracts_item_t *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return memcmp(left->event, right->event, CLUB_ID_BYTES) < 0;
}

static bool person_after(const window_t *window, uint32_t person, const contracts_item_t *after,
                         contracts_item_t *out) {
    int64_t from_utc = window->from_utc;
    if (after != NULL && person == after->person) {
        return contracts_next_shift(window->source, person, after, from_utc, window->to_utc, out);
    }
    if (after != NULL) {
        int64_t at_least = person > after->person ? after->start_utc : after->start_utc + 1;
        if (at_least > from_utc) from_utc = at_least;
    }
    return contracts_next_shift(window->source, person, NULL, from_utc, window->to_utc, out);
}

static bool global_next(const window_t *window, const contracts_item_t *after, contracts_item_t *out) {
    contracts_item_t candidate;
    uint32_t person = contracts_next_person(window->source->shifts, 0);
    bool found = false;
    while (person != 0) {
        if (person_after(window, person, after, &candidate) && (!found || global_before(&candidate, out))) {
            *out = candidate;
            found = true;
        }
        person = contracts_next_person(window->source->shifts, person);
    }
    return found;
}

static void take_row(const contracts_slice_t *slice, int32_t month_day, const contracts_item_t *item,
                     contracts_fingerprint_t *out) {
    contracts_row_t row;
    contracts_minutes_t minutes;
    if (item->night < month_day || item->night >= eutime_month_next(month_day)) return;
    if (!contracts_declared(slice, item->person, item->night)) return;
    contracts_row_of_item(item, &row);
    out->hash = contracts_hash_row(out->hash, &row);
    out->shifts++;
    if (contracts_item_minutes(slice, item, &minutes)) out->minutes += (uint32_t)minutes.worked;
}

bool contracts_fingerprint(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                           int32_t month_day, contracts_fingerprint_t *out) {
    contracts_source_t source = {shifts, cal};
    window_t window;
    contracts_item_t items[2];
    int current = 0;
    bool more;
    if (slice == NULL || shifts == NULL || cal == NULL || out == NULL || !contracts_month_ok(month_day)) return false;
    memset(out, 0, sizeof *out);
    out->hash = contracts_hash_start();
    window.source = &source;
    window.from_utc = eutime_night_start_utc(month_day - 1, CLUB_UTC_OFFSET_S);
    window.to_utc = eutime_night_start_utc(eutime_month_next(month_day) + 1, CLUB_UTC_OFFSET_S);
    more = global_next(&window, NULL, &items[0]);
    while (more) {
        take_row(slice, month_day, &items[current], out);
        more = global_next(&window, &items[current], &items[1 - current]);
        current = 1 - current;
    }
    return true;
}

static void month_finding(const contracts_walk_t *walk, int32_t month_day, uint8_t rule, uint32_t value) {
    contracts_finding_t finding;
    memset(&finding, 0, sizeof finding);
    finding.night = month_day;
    finding.rule = rule;
    finding.value = value > INT32_MAX ? INT32_MAX : (int32_t)value;
    walk->visit(walk->context, &finding);
}

static void month_findings(const contracts_walk_t *walk, int32_t month_day) {
    const contracts_approval_t *approval = contracts_approval(walk->slice, month_day);
    contracts_fingerprint_t now;
    if (!contracts_fingerprint(walk->slice, walk->source.shifts, walk->source.cal, month_day, &now)) return;
    if (approval == NULL) {
        if (now.shifts > 0) month_finding(walk, month_day, CONTRACTS_RULE_NOT_APPROVED, now.shifts);
        return;
    }
    if (approval->late != 0) month_finding(walk, month_day, CONTRACTS_RULE_APPROVED_LATE, approval->shifts);
    if (now.shifts != approval->shifts || now.hash != approval->hash) {
        month_finding(walk, month_day, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL, now.shifts);
    }
}

void contracts_walk_months(const contracts_walk_t *walk) {
    int32_t month_day;
    if (walk->blocking_only) return;
    for (month_day = eutime_month_first(walk->from_day); month_day != 0 && month_day <= walk->to_day;
         month_day = eutime_month_next(month_day)) {
        month_findings(walk, month_day);
    }
}
