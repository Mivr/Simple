#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/staff/ask_shifts/tests/ask_shifts_fuzz.h"

enum { STORED_MAX = 12, FOLD_CAP = 256, EXTRA_SLOT = 40, KIT_SHARE = 0x30 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX, 1700000000,
                                   2000000000};
static const int16_t offsets[] = {INT16_MIN, -1441, -1440, -60, 0, 60, 1440, 1441, INT16_MAX};
static const int32_t pays[] = {INT32_MIN, -2, -1, 0, 1000000, 1000001, INT32_MAX};
static const uint32_t persons[] = {0, 1, 2, 5, 99, UINT32_MAX};
static const uint32_t note_counts[] = {0, 511, 512, 513, UINT32_MAX};
static const char *const events[] = {"6b0f3c1e-4a2d-4c8e-9f10-2b7d5e8a1c33", "0d9e7a52-1c3b-4f6d-8e2a-5b4c3d2e1f00",
                                     "00000000-0000-4000-8000-000000000009", "e0000000-0000-4000-8000-000000000002",
                                     "7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10"};
static const char *const series_ids[] = {"9a8b7c6d-5e4f-4a3b-8c2d-1e0f9a8b7c6d",
                                         "1c2d3e4f-5a6b-4c7d-8e9f-0a1b2c3d4e5f",
                                         "00000000-0000-4000-8000-0000000000aa"};
static const char *const names[] = {"chef", "barman", "DJ", "door", "x\x01", "123456789012345678901234"};

static shifts_state base_roster;
static venue_calendar_calendar base_calendar;
static venue_people_people base_people;
static shifts_state work;
static venue_calendar_calendar calendar;
static bench_book book;
static _Alignas(8) unsigned char folded[FOLD_CAP];
static bool opened;

void ask_shifts_fuzz_require(bool holds) {
    if (!holds) abort();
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

static void fold_into(uint16_t kind, uint32_t bytes, int64_t time_us) {
    const ev_selector *selector = &shifts_module.selectors[0];
    ev_head head = {.len = bytes, .kind = kind, .seq = 1, .time_us = time_us};
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&work.roster, &head, folded);
    }
}

static void stored_position(uint64_t *state) {
    staff_position fact;
    const char *name = names[pick_of(state, sizeof names / sizeof names[0])];
    static const uint8_t numbers[] = {0, 1, 4, 5, 6, 31, 32, 33, 255};
    memset(&fact, 0, sizeof fact);
    fact.position = numbers[pick_of(state, sizeof numbers)];
    fact.pay_cents = pays[pick_of(state, sizeof pays / sizeof pays[0])];
    memcpy(fact.name, name, strlen(name));
    memcpy(folded, &fact, sizeof fact);
    fold_into(STAFF_SHIFTS_POSITION_SET, sizeof fact, (int64_t)next_random(state));
}

static void stored_defaults(uint64_t *state) {
    staff_defaults fact;
    staff_default_line line;
    memset(&fact, 0, sizeof fact);
    (void)bench_uuid(series_ids[pick_of(state, 3)], fact.series);
    fact.line_count = (uint16_t)pick_of(state, 14);
    memcpy(folded, &fact, sizeof fact);
    for (uint16_t index = 0; index < fact.line_count; index++) {
        line.position = (uint8_t)pick_of(state, 8);
        line.count = (uint8_t)next_random(state);
        line.start_offset = offsets[pick_of(state, sizeof offsets / sizeof offsets[0])];
        line.end_offset = offsets[pick_of(state, sizeof offsets / sizeof offsets[0])];
        memcpy(folded + sizeof fact + index * sizeof line, &line, sizeof line);
    }
    fold_into(STAFF_SHIFTS_DEFAULTS_SET, (uint32_t)(sizeof fact + fact.line_count * sizeof line),
              extremes[pick_of(state, sizeof extremes / sizeof extremes[0])]);
}

static void stored_row(uint64_t *state) {
    static const uint8_t slots[] = {0, 1, 2, 3, 16, 255};
    staff_shift_row fact;
    memset(&fact, 0, sizeof fact);
    (void)bench_uuid(events[pick_of(state, sizeof events / sizeof events[0])], fact.event);
    fact.position = (uint8_t)pick_of(state, 7);
    fact.slot = slots[pick_of(state, sizeof slots)];
    fact.flags = (uint8_t)next_random(state);
    fact.person = persons[pick_of(state, sizeof persons / sizeof persons[0])];
    fact.start_offset = offsets[pick_of(state, sizeof offsets / sizeof offsets[0])];
    fact.end_offset = offsets[pick_of(state, sizeof offsets / sizeof offsets[0])];
    fact.pay_cents = pays[pick_of(state, sizeof pays / sizeof pays[0])];
    memcpy(folded, &fact, sizeof fact);
    fold_into(STAFF_SHIFTS_ROW_SET, sizeof fact, 1000);
}

static void stored_note(uint64_t *state) {
    staff_note fact;
    memset(&fact, 0, sizeof fact);
    (void)bench_uuid(events[pick_of(state, sizeof events / sizeof events[0])], fact.event);
    fact.position = (uint8_t)pick_of(state, 7);
    fact.slot = (uint8_t)pick_of(state, 4);
    fact.note_bytes = (uint16_t)pick_of(state, 3);
    memcpy(folded, &fact, sizeof fact);
    memset(folded + sizeof fact, 'n', fact.note_bytes);
    fold_into(STAFF_SHIFTS_NOTE_SET, (uint32_t)(sizeof fact + fact.note_bytes), 1000);
}

static void stored_frozen(uint64_t *state) {
    staff_frozen fact;
    memset(&fact, 0, sizeof fact);
    (void)bench_uuid(events[2u + pick_of(state, 2)], fact.event);
    if (pick_of(state, 2) == 0u) (void)bench_uuid(series_ids[pick_of(state, 3)], fact.series);
    fact.start_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    fact.end_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    memcpy(folded, &fact, sizeof fact);
    fold_into(STAFF_SHIFTS_EVENT_FROZEN, sizeof fact, 1000);
}

static void stored_extra(uint64_t *state) {
    venue_calendar_entry *entry = &calendar.events[EXTRA_SLOT + pick_of(state, 2)];
    memset(entry, 0, sizeof *entry);
    entry->used = 1;
    (void)bench_uuid(events[2u + pick_of(state, 2)], entry->core.event_id);
    entry->core.brand = (uint8_t)pick_of(state, 2);
    entry->core.status = (uint8_t)pick_of(state, 4);
    entry->core.start_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    entry->core.end_utc = extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
    if (pick_of(state, 2) == 0u) (void)bench_uuid(series_ids[pick_of(state, 3)], entry->series);
}

static void fold_stored(uint64_t *state) {
    uint64_t kind = pick_of(state, 6);
    if (kind == 0u) stored_position(state);
    if (kind == 1u) stored_defaults(state);
    if (kind == 2u) stored_row(state);
    if (kind == 3u) stored_note(state);
    if (kind == 4u) stored_frozen(state);
    if (kind == 5u) stored_extra(state);
}

static const void *kit_state(const char *selector) {
    uint32_t bytes = 0;
    const void *found = evtest_state(&ask_shifts_bench_kit()->bench, selector, &bytes);
    ask_shifts_fuzz_require(found != NULL);
    return found;
}

static void open_once(void) {
    if (opened) return;
    ask_shifts_fuzz_require(ask_shifts_bench_scene());
    memcpy(&base_roster.roster, kit_state("staff.roster"), sizeof base_roster.roster);
    memcpy(&base_calendar, kit_state("venue.calendar"), sizeof base_calendar);
    memcpy(&base_people, kit_state("venue.people"), sizeof base_people);
    opened = true;
}

void fuzz_prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    memcpy(&state, data + 24, sizeof state);
    open_once();
    work = base_roster;
    calendar = base_calendar;
    for (uint8_t record = 0; record < stored; record++) fold_stored(&state);
    if ((data[14] & 3u) == 0u) work.roster.n_notes = note_counts[pick_of(&state, sizeof note_counts / sizeof note_counts[0])];
}

shifts_reader fuzz_reader(void) {
    shifts_reader reader = {.roster = &work.roster, .calendar = &calendar};
    return reader;
}

static void kit_ready(void) {
    evtest_kit *kit = ask_shifts_bench_kit();
    if (evtest_kit_spoiled(kit)) ask_shifts_fuzz_require(ask_shifts_bench_open());
    kit->journal_used = 0;
    kit->bench.next_seq = 1;
    ask_shifts_fuzz_require(evtest_kit_preset(kit, "venue.people", &base_people, sizeof base_people) == EVTEST_OK);
}

static bool through_kit(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen) {
    kit_ready();
    ask_shifts_fuzz_require(evtest_kit_preset(ask_shifts_bench_kit(), "staff.roster", &work.roster, sizeof work.roster) == EVTEST_OK);
    ask_shifts_fuzz_require(evtest_kit_preset(ask_shifts_bench_kit(), "venue.calendar", &calendar, sizeof calendar) == EVTEST_OK);
    if (ask_shifts_bench_send(call, send->tail, send->tail_bytes, (send->flags & 2u) != 0u) != EVTEST_OK) return false;
    seen->count = ask_shifts_bench_outputs();
    if (seen->count > 0u) ask_shifts_fuzz_require(ask_shifts_bench_output(0, &seen->kind, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen) {
    bench_scene_state scene = {.tail = send->tail, .tail_bytes = send->tail_bytes,
                               .scratch_bytes = sizeof(ask_shifts_scratch), .roster = &work.roster,
                               .calendar = &calendar, .people = &base_people};
    book.without_state = false;
    bench_direct(&scene, call, &book);
    ask_shifts_fuzz_require(book.commits == book.reserves);
    seen->count = book.commits;
    seen->kind = book.reserved_kind;
    seen->payload = book.bytes;
    seen->bytes = book.reserved_bytes;
}

bool fuzz_deliver(const call_request *call, const fuzz_sending *send, fuzz_delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if ((send->flags & KIT_SHARE) == 0u) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}
