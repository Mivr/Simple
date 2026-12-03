#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/src/contracts_glue.h"

static bool global_before(const contracts_item *left, const contracts_item *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    if (left->slot != right->slot) return left->slot < right->slot;
    return memcmp(left->event, right->event, STAFF_ID_BYTES) < 0;
}

static bool person_after(const contracts_pick *window, const contracts_item *after, contracts_item *out) {
    contracts_pick pick = *window;
    if (after != NULL && pick.person == after->person) return contracts_next_shift(&pick, after, out);
    if (after != NULL) {
        int64_t at_least = pick.person > after->person ? after->start_utc : after->start_utc + 1;
        if (at_least > pick.from_utc) pick.from_utc = at_least;
    }
    return contracts_next_shift(&pick, NULL, out);
}

static bool global_next(const contracts_pick *window, const contracts_item *after, contracts_item *out) {
    const shifts_roster *roster = window->world->reader->roster;
    contracts_pick pick = *window;
    contracts_item candidate;
    bool found = false;
    pick.person = contracts_next_person(roster, 0);
    while (pick.person != 0) {
        if (person_after(&pick, after, &candidate) && (!found || global_before(&candidate, out))) {
            *out = candidate;
            found = true;
        }
        pick.person = contracts_next_person(roster, pick.person);
    }
    return found;
}

static void take_row(const contracts_book *book, int32_t month_day, const contracts_item *item, contracts_print *out) {
    staff_schedule_row row;
    contracts_minutes minutes;
    if (item->night < month_day || item->night >= eutime_month_next(month_day)) return;
    if (!contracts_declared(book, item->person, item->night)) return;
    contracts_row_of_item(item, &row);
    out->hash = contracts_hash_row(out->hash, &row);
    out->shifts++;
    if (contracts_item_minutes(book, item, &minutes)) out->minutes += (uint32_t)minutes.worked;
}

bool contracts_fingerprint(const contracts_world *world, int32_t month_day, contracts_print *out) {
    contracts_pick window = {.world = world};
    contracts_item items[2];
    int current = 0;
    bool more;
    if (world == NULL || world->book == NULL || world->reader == NULL || out == NULL) return false;
    if (world->reader->roster == NULL || world->reader->calendar == NULL || !contracts_month_ok(month_day)) {
        return false;
    }
    memset(out, 0, sizeof *out);
    out->hash = contracts_hash_start();
    window.from_utc = eutime_night_start_utc(month_day - 1, CONTRACTS_UTC_OFFSET_S);
    window.to_utc = eutime_night_start_utc(eutime_month_next(month_day) + 1, CONTRACTS_UTC_OFFSET_S);
    more = global_next(&window, NULL, &items[0]);
    while (more) {
        take_row(world->book, month_day, &items[current], out);
        more = global_next(&window, &items[current], &items[1 - current]);
        current = 1 - current;
    }
    return true;
}

static void month_finding(const contracts_walk *walk, int32_t month_day, uint8_t rule, uint32_t value) {
    contracts_finding finding;
    memset(&finding, 0, sizeof finding);
    finding.night = month_day;
    finding.rule = rule;
    finding.value = value > INT32_MAX ? INT32_MAX : (int32_t)value;
    walk->visit(walk->context, &finding);
}

static void month_findings(const contracts_walk *walk, int32_t month_day) {
    const staff_approval *approval = contracts_approval_of(walk->world->book, month_day);
    contracts_print now;
    if (!contracts_fingerprint(walk->world, month_day, &now)) return;
    if (approval == NULL) {
        if (now.shifts > 0) month_finding(walk, month_day, CONTRACTS_RULE_NOT_APPROVED, now.shifts);
        return;
    }
    if (approval->late != 0) month_finding(walk, month_day, CONTRACTS_RULE_APPROVED_LATE, approval->shifts);
    if (now.shifts != approval->shifts || now.hash != approval->hash) {
        month_finding(walk, month_day, CONTRACTS_RULE_CHANGED_SINCE_APPROVAL, now.shifts);
    }
}

void contracts_walk_months(const contracts_walk *walk) {
    if (walk->blocking_only) return;
    for (int32_t month_day = eutime_month_first(walk->range.from_day);
         month_day != 0 && month_day <= walk->range.to_day; month_day = eutime_month_next(month_day)) {
        month_findings(walk, month_day);
    }
}
