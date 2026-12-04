#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

enum { MINUTE_S = 60, EVENT_MARK = 0xE7, BRAND = 1 };

static venue_calendar_calendar calendar_image;
static venue_people_people people_image;

venue_calendar_calendar *bench_calendar_image(void) {
    return &calendar_image;
}

venue_people_people *bench_people_image(void) {
    return &people_image;
}

int32_t bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t bench_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int64_t bench_at(const char *date, int hour, int minute) {
    return eutime_local_to_utc(bench_day(date), hour * BENCH_HOUR + minute * MINUTE_S, CONTRACTS_UTC_OFFSET_S);
}

bool bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = bench_now_us(), .stored = true};
    return evtest_kit_fold(bench_kit(), &event) == EVTEST_OK;
}

bool bench_person(uint32_t number, const char *name, const char *email) {
    venue_people_person *person = NULL;
    if (people_image.n_people >= PEOPLE_CAP || strlen(name) > PEOPLE_NAME_MAX || strlen(email) > PEOPLE_EMAIL_MAX) {
        return false;
    }
    person = &people_image.person[people_image.n_people++];
    memset(person, 0, sizeof *person);
    person->number = number;
    person->active = 1;
    memcpy(person->name, name, strlen(name));
    memcpy(person->email, email, strlen(email));
    return evtest_kit_preset(bench_kit(), "venue.people", &people_image, sizeof people_image) == EVTEST_OK;
}

bool bench_position(uint8_t number, const char *name) {
    staff_position position = {.position = number, .pay_cents = 5000};
    if (strlen(name) > sizeof position.name) return false;
    memcpy(position.name, name, strlen(name));
    return bench_fold(STAFF_SHIFTS_POSITION_SET, &position, sizeof position);
}

staff_contract bench_contract_of(uint32_t person, uint8_t kind, const char *start, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = bench_day(start),
                               .daily_minutes = daily_minutes};
    return contract;
}

bool bench_contract(const staff_contract *contract) {
    staff_contract fact = *contract;
    if (fact.contract == 0u) fact.contract = (uint16_t)(bench_book_state()->n_contracts + 1u);
    return bench_fold(STAFF_CONTRACTS_CONTRACT_SET, &fact, sizeof fact) &&
           bench_book_state()->n_contracts >= fact.contract;
}

static void event_id(uint8_t identity[STAFF_ID_BYTES], unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
    identity[2] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static venue_calendar_entry *calendar_slot(unsigned number) {
    uint8_t identity[STAFF_ID_BYTES];
    event_id(identity, number);
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        venue_calendar_entry *entry = &calendar_image.events[index];
        if (entry->used != 0 && memcmp(entry->core.event_id, identity, sizeof identity) == 0) return entry;
    }
    for (unsigned index = 0; index < VENUE_CALENDAR_EVENTS_CAP; index++) {
        if (calendar_image.events[index].used == 0) return &calendar_image.events[index];
    }
    return NULL;
}

static bool place_event(unsigned number, int64_t start, int64_t end) {
    venue_calendar_entry *entry = calendar_slot(number);
    if (entry == NULL) return false;
    if (entry->used != 0) return true;
    calendar_image.n_events++;
    entry->used = 1;
    entry->core.start_utc = start;
    entry->core.end_utc = end;
    entry->core.brand = BRAND;
    entry->core.status = 1;
    entry->core.kind = 1;
    event_id(entry->core.event_id, number);
    return evtest_kit_preset(bench_kit(), "venue.calendar", &calendar_image, sizeof calendar_image) == EVTEST_OK;
}

static uint8_t next_slot(const uint8_t identity[STAFF_ID_BYTES], uint8_t position) {
    const shifts_roster *roster = bench_reader().roster;
    uint8_t taken = 0;
    for (uint32_t index = 0; index < SHIFTS_EVENTS_CAP; index++) {
        const shifts_entry *entry = &roster->event[index];
        if (entry->state == SHIFTS_ENTRY_FREE || memcmp(entry->identity, identity, STAFF_ID_BYTES) != 0) continue;
        for (uint32_t row = 0; row < entry->n_rows && row < SHIFTS_PER_EVENT; row++) {
            if (entry->row[row].position == position) taken++;
        }
    }
    return (uint8_t)(taken + 1u);
}

bool bench_shift(const bench_shift_spec *spec) {
    int64_t start = bench_at(spec->night, spec->hour, 0);
    staff_shift_row row = {.position = spec->position, .person = spec->person,
                           .flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, .pay_cents = STAFF_PAY_NONE};
    if (!place_event(spec->event, start, start + (int64_t)spec->minutes * MINUTE_S)) return false;
    event_id(row.event, spec->event);
    row.slot = next_slot(row.event, spec->position);
    return bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool bench_world(const char *date, int hour) {
    if (!bench_open()) return false;
    bench_set_now(date, hour);
    if (!bench_position(BENCH_BAR, "Bar") || !bench_position(BENCH_DOOR, "Door") ||
        !bench_position(BENCH_BOOTH, "Booth")) {
        return false;
    }
    return bench_person(BENCH_ANA, "Ana Petrova", "ana@example.test") &&
           bench_person(BENCH_BAR_A, "Bar A", "bar-a@example.test") &&
           bench_person(BENCH_CAI, "Cai Sample", "cai@example.test");
}
