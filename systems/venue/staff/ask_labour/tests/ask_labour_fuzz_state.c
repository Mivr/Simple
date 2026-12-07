#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/ask_labour/tests/ask_labour_fuzz.h"

enum { STORED_MAX = 10, FOLD_CAP = 256, EXTRA_SLOT = 40, KIT_SHARE = 0x30, EVENT_MARK = 0xE7, BASE_EVENTS = 6 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX, 1793995200,
                                   1794600000, 4102444800};
static const int32_t day_values[] = {INT32_MIN, -1, 0, STAFF_DAY_MIN, 20727, 20758, STAFF_DAY_MAX, INT32_MAX};
static const uint32_t person_values[] = {0, 1, 2, 3, 4, 128, UINT32_MAX};
static const uint16_t minute_values[] = {0, 59, 60, 240, 465, 479, 480, UINT16_MAX};
static const int16_t offset_values[] = {INT16_MIN, -1441, -60, 0, 60, 1440, INT16_MAX};
static const unsigned event_numbers[] = {1, 2, 3, 4, 5, 6, 7, 256};

static contracts_book base_book;
static shifts_state base_roster;
static venue_calendar_calendar base_calendar;
static venue_people_people base_people;
static contracts_book book_work;
static shifts_state roster_work;
static venue_calendar_calendar calendar_work;
static venue_people_people people_work;
static bench_book direct_book;
static _Alignas(8) unsigned char folded[FOLD_CAP];
static bool opened;

void labour_fuzz_require(bool holds) {
    if (!holds) abort();
}

void fuzz_keep_people(void) {
    people_work = base_people;
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint64_t pick_of(uint64_t *state, uint64_t count) {
    return next_random(state) % count;
}

static void fold_into(const ev_module *module, void *state, uint16_t kind, uint32_t bytes) {
    const ev_selector *selector = &module->selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = 1000};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(state, &head, folded);
    }
}

static void stored_contract(uint64_t *state) {
    staff_contract fact;
    memset(&fact, 0, sizeof fact);
    fact.contract = (uint16_t)(pick_of(state, 2) == 0u ? pick_of(state, 5) : 64u + pick_of(state, 2));
    fact.kind = (uint8_t)pick_of(state, 6);
    fact.person = person_values[pick_of(state, sizeof person_values / sizeof person_values[0])];
    fact.start_day = day_values[pick_of(state, sizeof day_values / sizeof day_values[0])];
    fact.end_day = pick_of(state, 2) == 0u ? 0 : day_values[pick_of(state, sizeof day_values / sizeof day_values[0])];
    fact.daily_minutes = minute_values[pick_of(state, sizeof minute_values / sizeof minute_values[0])];
    fact.reference_months = (uint8_t)pick_of(state, 6);
    fact.period_start_day = pick_of(state, 2) == 0u ? 0 : 20758;
    fact.break_minutes = (uint8_t)pick_of(state, 62);
    fact.flags = (uint8_t)pick_of(state, 3);
    memcpy(folded, &fact, sizeof fact);
    fold_into(&contracts_module, &book_work, STAFF_CONTRACTS_CONTRACT_SET, sizeof fact);
}

static void stored_role(uint64_t *state) {
    staff_role fact;
    memset(&fact, 0, sizeof fact);
    fact.position = (uint8_t)pick_of(state, 40);
    fact.role = (uint8_t)pick_of(state, 4);
    memcpy(folded, &fact, sizeof fact);
    fold_into(&contracts_module, &book_work, STAFF_CONTRACTS_ROLE_SET, sizeof fact);
}

static void event_identity(uint8_t identity[STAFF_ID_BYTES], unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
    identity[2] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static void stored_row(uint64_t *state) {
    static const uint8_t slots[] = {0, 1, 2, 16, 255};
    staff_shift_row fact;
    memset(&fact, 0, sizeof fact);
    event_identity(fact.event, event_numbers[pick_of(state, sizeof event_numbers / sizeof event_numbers[0])]);
    fact.position = (uint8_t)pick_of(state, 5);
    fact.slot = slots[pick_of(state, sizeof slots)];
    fact.flags = (uint8_t)next_random(state);
    fact.person = person_values[pick_of(state, sizeof person_values / sizeof person_values[0])];
    fact.start_offset = offset_values[pick_of(state, sizeof offset_values / sizeof offset_values[0])];
    fact.end_offset = offset_values[pick_of(state, sizeof offset_values / sizeof offset_values[0])];
    fact.pay_cents = STAFF_PAY_NONE;
    memcpy(folded, &fact, sizeof fact);
    fold_into(&shifts_module, &roster_work.roster, STAFF_SHIFTS_ROW_SET, sizeof fact);
}

static void stored_event(uint64_t *state) {
    venue_calendar_entry *entry = &calendar_work.events[EXTRA_SLOT + pick_of(state, 3)];
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    event_identity(entry->core.event_id, event_numbers[pick_of(state, sizeof event_numbers / sizeof event_numbers[0])]);
    entry->core.brand = (uint8_t)pick_of(state, 2);
    entry->core.status = (uint8_t)pick_of(state, 4);
    entry->core.kind = 1;
    entry->core.start_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    entry->core.end_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
}

static void stored_people(uint64_t *state) {
    static const uint32_t counts[] = {0, 1, 3, PEOPLE_CAP, PEOPLE_CAP + 1u, UINT32_MAX};
    venue_people_person *person = &people_work.person[pick_of(state, 4)];
    people_work.n_people = counts[pick_of(state, sizeof counts / sizeof counts[0])];
    if (pick_of(state, 2) == 0u) memset(person->name, 'n', sizeof person->name);
    if (pick_of(state, 2) == 0u) memset(person->email, 'e', sizeof person->email);
    person->active = (uint8_t)pick_of(state, 3);
}

static void fold_stored(uint64_t *state) {
    uint64_t kind = pick_of(state, 5);
    if (kind == 0u) stored_contract(state);
    if (kind == 1u) stored_role(state);
    if (kind == 2u) stored_row(state);
    if (kind == 3u) stored_event(state);
    if (kind == 4u) stored_people(state);
}

static bool base_shifts(void) {
    static const bench_shift_spec specs[BASE_EVENTS] = {
        {1, "2026-11-06", 22, 480, BENCH_BAR, BENCH_BAR_A}, {2, "2026-11-13", 22, 480, BENCH_BAR, BENCH_BAR_A},
        {3, "2026-11-07", 22, 480, BENCH_DOOR, BENCH_CAI},  {4, "2026-12-04", 22, 480, BENCH_BAR, BENCH_BAR_A},
        {5, "2026-12-05", 14, 240, BENCH_DOOR, BENCH_BAR_A}, {6, "2027-02-12", 22, 360, BENCH_BOOTH, BENCH_ANA}};
    return bench_shifts(specs, BASE_EVENTS);
}

static bool base_world(void) {
    staff_contract employed = bench_employed(BENCH_BAR_A, "2026-10-01", "2026-11");
    staff_contract owner = bench_contract_of(BENCH_CAI, STAFF_KIND_OWNER, "2026-01-01", 0);
    staff_contract civil = bench_contract_of(BENCH_ANA, STAFF_KIND_CIVIL, "2026-01-01", 0);
    if (!bench_world("2026-10-28", 18)) return false;
    return ask_labour_bench_contract(&employed) && ask_labour_bench_contract(&owner) && ask_labour_bench_contract(&civil) && base_shifts();
}

static const void *kit_state(const char *selector) {
    uint32_t bytes = 0;
    const void *found = evtest_state(&labour_bench_kit()->bench, selector, &bytes);
    labour_fuzz_require(found != NULL);
    return found;
}

static void open_once(void) {
    if (opened) return;
    labour_fuzz_require(base_world());
    memcpy(&base_book, kit_state("staff.contracts"), sizeof base_book);
    memcpy(&base_roster.roster, kit_state("staff.roster"), sizeof base_roster.roster);
    memcpy(&base_calendar, kit_state("venue.calendar"), sizeof base_calendar);
    memcpy(&base_people, kit_state("venue.people"), sizeof base_people);
    opened = true;
}

void labour_fuzz_prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    memcpy(&state, data + 24, sizeof state);
    open_once();
    book_work = base_book;
    roster_work = base_roster;
    calendar_work = base_calendar;
    people_work = base_people;
    for (uint8_t record = 0; record < stored; record++) fold_stored(&state);
}

static void kit_ready(void) {
    evtest_kit *kit = labour_bench_kit();
    if (evtest_kit_spoiled(kit)) labour_fuzz_require(labour_bench_open());
    kit->journal_used = 0;
    kit->bench.next_seq = 1;
    labour_fuzz_require(evtest_kit_preset(kit, "staff.contracts", &book_work, sizeof book_work) == EVTEST_OK);
    labour_fuzz_require(evtest_kit_preset(kit, "staff.roster", &roster_work.roster, sizeof roster_work.roster) == EVTEST_OK);
    labour_fuzz_require(evtest_kit_preset(kit, "venue.calendar", &calendar_work, sizeof calendar_work) == EVTEST_OK);
    labour_fuzz_require(evtest_kit_preset(kit, "venue.people", &people_work, sizeof people_work) == EVTEST_OK);
}

static bool through_kit(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen) {
    kit_ready();
    bench_set_time_us(send->time_us);
    if (labour_bench_send(call, send->tail, send->tail_bytes, (send->flags & 2u) != 0u) != EVTEST_OK) return false;
    seen->count = labour_bench_outputs();
    if (seen->count > 0u) labour_fuzz_require(labour_bench_output(0, &seen->kind, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen) {
    bench_scene_state scene = {.tail = send->tail, .tail_bytes = send->tail_bytes, .time_us = send->time_us,
                               .scratch_bytes = sizeof(ask_labour_scratch), .book = &book_work,
                               .roster = &roster_work.roster, .calendar = &calendar_work, .people = &people_work};
    direct_book.without_state = false;
    labour_bench_direct(&scene, call, &direct_book);
    labour_fuzz_require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

const contracts_book *fuzz_book(void) {
    return &book_work;
}

bool labour_fuzz_deliver(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if ((send->flags & KIT_SHARE) == 0u) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}
