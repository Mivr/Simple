#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/ask_labour/tests/ask_labour_bench.h"

enum { MINUTE_S = 60, EVENT_MARK = 0xE7, BRAND = 1 };

static venue_calendar_calendar calendar_image;
static venue_people_people people_image;

venue_calendar_calendar *labour_bench_calendar_image(void) {
    return &calendar_image;
}

venue_people_people *labour_bench_people_image(void) {
    return &people_image;
}

int32_t ask_labour_bench_day(const char *text) {
    int32_t day = 0;
    if (!eutime_day_from_text(core_str_from_cstr(text), &day)) return 0;
    return day;
}

int32_t ask_labour_bench_month(const char *text) {
    int32_t month_first = 0;
    if (!eutime_month_from_text(core_str_from_cstr(text), &month_first)) return 0;
    return month_first;
}

int64_t ask_labour_bench_at(const char *date, int32_t hour, int32_t minute) {
    return eutime_local_to_utc(ask_labour_bench_day(date), hour * BENCH_HOUR + minute * MINUTE_S, CONTRACTS_UTC_OFFSET_S);
}

bool labour_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = ask_labour_bench_now_us(), .stored = true};
    return evtest_kit_fold(labour_bench_kit(), &event) == EVTEST_OK;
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
    return evtest_kit_preset(labour_bench_kit(), "venue.people", &people_image, sizeof people_image) == EVTEST_OK;
}

bool labour_bench_position(uint8_t number, const char *name) {
    staff_position position = {.position = number, .pay_cents = 5000};
    if (strlen(name) > sizeof position.name) return false;
    memcpy(position.name, name, strlen(name));
    return labour_bench_fold(STAFF_SHIFTS_POSITION_SET, &position, sizeof position);
}

staff_contract bench_contract_of(uint32_t person, uint8_t kind, const char *start, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = ask_labour_bench_day(start),
                               .daily_minutes = daily_minutes};
    return contract;
}

staff_contract bench_employed(uint32_t person, const char *start, const char *period_month) {
    staff_contract contract = bench_contract_of(person, STAFF_KIND_PART_TIME, start, BENCH_PART_DAILY);
    contract.register_day = contract.start_day;
    contract.medical_day = contract.start_day;
    contract.break_minutes = BENCH_BREAK;
    contract.reference_months = 1;
    contract.period_start_day = ask_labour_bench_month(period_month);
    return contract;
}

bool ask_labour_bench_contract(const staff_contract *contract) {
    staff_contract fact = *contract;
    if (fact.contract == 0u) fact.contract = (uint16_t)(bench_book_state()->n_contracts + 1u);
    return labour_bench_fold(STAFF_CONTRACTS_CONTRACT_SET, &fact, sizeof fact) &&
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
    return true;
}

static uint8_t next_slot(const uint8_t identity[STAFF_ID_BYTES], uint8_t position) {
    const shifts_roster *roster = ask_labour_bench_reader().roster;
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

static bool fold_row(const bench_shift_spec *spec) {
    staff_shift_row row = {.position = spec->position, .person = spec->person,
                           .flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, .pay_cents = STAFF_PAY_NONE};
    event_id(row.event, spec->event);
    row.slot = next_slot(row.event, spec->position);
    return labour_bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

bool bench_shifts(const bench_shift_spec *specs, unsigned count) {
    for (unsigned index = 0; index < count; index++) {
        int64_t start = ask_labour_bench_at(specs[index].night, specs[index].hour, 0);
        if (!place_event(specs[index].event, start, start + (int64_t)specs[index].minutes * MINUTE_S)) return false;
    }
    if (evtest_kit_preset(labour_bench_kit(), "venue.calendar", &calendar_image, sizeof calendar_image) != EVTEST_OK) {
        return false;
    }
    for (unsigned index = 0; index < count; index++) {
        if (!fold_row(&specs[index])) return false;
    }
    return true;
}

bool ask_labour_bench_shift(const bench_shift_spec *spec) {
    return bench_shifts(spec, 1);
}

bool bench_world(const char *date, int hour) {
    if (!labour_bench_open()) return false;
    ask_labour_bench_set_now(date, hour);
    if (!labour_bench_position(BENCH_BAR, "Bar") || !labour_bench_position(BENCH_DOOR, "Door") ||
        !labour_bench_position(BENCH_BOOTH, "Booth")) {
        return false;
    }
    return bench_person(BENCH_ANA, "Ana Petrova", "ana@example.test") &&
           bench_person(BENCH_BAR_A, "Bar A", "bar-a@example.test") &&
           bench_person(BENCH_CAI, "Cai Sample", "cai@example.test");
}

staff_schedule_row labour_bench_row(uint32_t event, const char *night, int32_t hour, int32_t minutes) {
    staff_schedule_row row = {.start_utc = ask_labour_bench_at(night, hour, 0), .position = BENCH_BAR, .slot = 1,
                              .event_first = (uint32_t)EVENT_MARK | ((uint32_t)(event & 0xFFFFu) << 8)};
    row.end_utc = row.start_utc + (int64_t)minutes * MINUTE_S;
    return row;
}

static uint64_t mix(uint64_t hash, uint64_t value, int bytes) {
    for (int index = 0; index < bytes; index++) hash = (hash ^ (uint8_t)(value >> (8 * index))) * 1099511628211u;
    return hash;
}

uint64_t ask_labour_bench_hash(const staff_schedule_row *rows, uint16_t count) {
    uint64_t hash = 14695981039346656037u;
    for (uint16_t index = 0; index < count; index++) {
        hash = mix(hash, (uint64_t)rows[index].start_utc, 8);
        hash = mix(hash, (uint64_t)rows[index].end_utc, 8);
        hash = mix(hash, rows[index].person, 4);
        hash = mix(hash, rows[index].position, 1);
        hash = mix(hash, rows[index].slot, 1);
    }
    return hash;
}
