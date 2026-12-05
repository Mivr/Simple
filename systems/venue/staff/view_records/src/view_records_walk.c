#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/view_records/src/view_records_glue.h"

static bool view_records_declared_in(const staff_contract *contract, const view_records_days *days) {
    if (contract->kind < STAFF_KIND_PART_TIME || contract->kind > STAFF_KIND_OWNER) return false;
    if (contract->start_day > days->to_day) return false;
    return contract->end_day == 0 || contract->end_day >= days->from_day;
}

uint32_t view_records_next_declared(const view_records_subject *subject, uint32_t after, const view_records_days *days) {
    uint32_t best = 0;
    uint32_t used = contracts_used(subject->book);
    for (uint32_t index = 0; index < used; index++) {
        const staff_contract *contract = &subject->book->contract[index];
        if (!view_records_declared_in(contract, days) || contract->person <= after) continue;
        if (best == 0 || contract->person < best) best = contract->person;
    }
    return best;
}

int32_t view_records_night_of(const shifts_person_shift *item) {
    return eutime_night(item->event.start_utc, VENUE_CALENDAR_UTC_OFFSET_S);
}

static bool view_records_key_before(const shifts_person_shift *left, const shifts_person_shift *right) {
    if (left->shift.start_utc != right->shift.start_utc) return left->shift.start_utc < right->shift.start_utc;
    if (left->shift.position != right->shift.position) return left->shift.position < right->shift.position;
    if (left->shift.slot != right->shift.slot) return left->shift.slot < right->shift.slot;
    return memcmp(left->event.identity, right->event.identity, STAFF_ID_BYTES) < 0;
}

static void view_records_insert(view_records_scratch *scratch, size_t count, uint16_t entry) {
    size_t place = count;
    while (place > 0 && view_records_key_before(&scratch->mine[entry], &scratch->mine[scratch->order[place - 1u]])) {
        scratch->order[place] = scratch->order[place - 1u];
        place--;
    }
    scratch->order[place] = entry;
}

size_t view_records_collect(const view_records_subject *subject, uint32_t person, const view_records_days *days) {
    view_records_scratch *scratch = subject->scratch;
    int64_t from_utc = eutime_night_start_utc(days->from_day - 1, VENUE_CALENDAR_UTC_OFFSET_S);
    int64_t to_utc = eutime_night_start_utc(days->to_day + 2, VENUE_CALENDAR_UTC_OFFSET_S);
    shifts_query query = {.person = person, .from_utc = from_utc, .to_utc = to_utc};
    size_t found = shifts_of_person(&subject->reader, &query, scratch->mine, VIEW_RECORDS_MINE_CAP);
    size_t kept = 0;
    for (size_t index = 0; index < found && index < VIEW_RECORDS_MINE_CAP; index++) {
        int64_t start = scratch->mine[index].shift.start_utc;
        if (start < from_utc || start >= to_utc) continue;
        view_records_insert(scratch, kept, (uint16_t)index);
        kept++;
    }
    return kept;
}

const shifts_person_shift *view_records_collected(const view_records_subject *subject, size_t index) {
    return &subject->scratch->mine[subject->scratch->order[index]];
}
