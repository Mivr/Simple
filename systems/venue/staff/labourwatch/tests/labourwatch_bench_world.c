#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_bench.h"

enum { EVENT_MARK = 0xE7, BRAND = 1, PLANNED_BYTES = 64 };

static venue_calendar_calendar calendar_image;
static uint16_t contracts_held;

static void event_id(uint8_t identity[STAFF_ID_BYTES], unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
    identity[2] = (uint8_t)(number >> 8);
    identity[15] = (uint8_t)number;
}

static bool place_event(unsigned number, int64_t start_utc, int64_t end_utc) {
    venue_calendar_entry *entry;
    if (calendar_image.n_events >= VENUE_CALENDAR_EVENTS_CAP) return false;
    entry = &calendar_image.events[calendar_image.n_events++];
    entry->used = 1;
    entry->core.start_utc = start_utc;
    entry->core.end_utc = end_utc;
    entry->core.brand = BRAND;
    entry->core.status = 1;
    entry->core.kind = 1;
    event_id(entry->core.event_id, number);
    return evtest_kit_preset(labourwatch_bench_kit(), "venue.calendar", &calendar_image, sizeof calendar_image) == EVTEST_OK;
}

static bool fold_position(uint8_t number, const char *name) {
    staff_position position = {.position = number, .pay_cents = 5000};
    memcpy(position.name, name, strlen(name));
    return labourwatch_bench_fold(STAFF_SHIFTS_POSITION_SET, &position, sizeof position, true) == EVTEST_OK;
}

bool labourwatch_bench_scene(void) {
    memset(&calendar_image, 0, sizeof calendar_image);
    contracts_held = 0;
    if (!labourwatch_bench_open()) return false;
    return fold_position(BENCH_BAR, "Bar") && fold_position(BENCH_DOOR, "Door") && fold_position(BENCH_BOOTH, "Booth");
}

bool labourwatch_bench_shift(const bench_shift_spec *spec) {
    int64_t start_utc = labourwatch_bench_at(spec->night, spec->start_hour, spec->start_minute);
    int64_t end_utc = start_utc + (int64_t)spec->minutes * 60;
    staff_shift_row row = {.position = spec->position, .slot = 1, .person = spec->person,
                           .flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, .pay_cents = STAFF_PAY_NONE};
    event_id(row.event, spec->event);
    if (!place_event(spec->event, start_utc, end_utc)) return false;
    return labourwatch_bench_fold(STAFF_SHIFTS_ROW_SET, &row, sizeof row, true) == EVTEST_OK;
}

staff_contract labourwatch_bench_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = labourwatch_bench_day(start_day),
                               .daily_minutes = daily_minutes};
    if (kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = BENCH_BREAK;
    }
    return contract;
}

staff_contract labourwatch_bench_summarised(uint32_t person, const char *start_day, const char *period_month) {
    staff_contract contract = labourwatch_bench_contract(person, STAFF_KIND_PART_TIME, start_day, BENCH_PART_DAILY);
    contract.reference_months = 1;
    contract.period_start_day = labourwatch_bench_month(period_month);
    contract.flags = CONTRACTS_NIGHT_WORKER;
    return contract;
}

bool labourwatch_bench_put(const staff_contract *contract) {
    staff_contract held = *contract;
    held.contract = (uint16_t)(contracts_held + 1u);
    if (labourwatch_bench_fold(STAFF_CONTRACTS_CONTRACT_SET, &held, sizeof held, true) != EVTEST_OK) return false;
    contracts_held++;
    return true;
}

bool bench_role(uint8_t position, uint8_t role) {
    staff_role fact = {.position = position, .role = role};
    return labourwatch_bench_fold(STAFF_CONTRACTS_ROLE_SET, &fact, sizeof fact, true) == EVTEST_OK;
}

bool bench_approve(int32_t month_day, const staff_schedule_row *row) {
    _Alignas(8) unsigned char packed[PLANNED_BYTES];
    staff_planned planned = {.month_day = month_day, .index = 0, .row_count = 1};
    staff_approval approval = {.hash = 1, .month_day = month_day, .person = BENCH_ANA, .shifts = 1, .minutes = 60};
    memcpy(packed, &planned, sizeof planned);
    memcpy(packed + sizeof planned, row, sizeof *row);
    if (labourwatch_bench_fold(STAFF_CONTRACTS_PLANNED_SET, packed, sizeof planned + sizeof *row, true) != EVTEST_OK) return false;
    return labourwatch_bench_fold(STAFF_CONTRACTS_APPROVED, &approval, sizeof approval, true) == EVTEST_OK;
}

static venue_money_night *night_slot(int32_t night) {
    venue_money_money *money = labourwatch_bench_money();
    uint32_t place = 0;
    while (place < money->n_nights && money->night[place].night < night) place++;
    if (place < money->n_nights && money->night[place].night == night) return &money->night[place];
    memmove(&money->night[place + 1], &money->night[place], (money->n_nights - place) * sizeof money->night[0]);
    memset(&money->night[place], 0, sizeof money->night[0]);
    money->night[place].night = night;
    money->n_nights++;
    return &money->night[place];
}

bool labourwatch_bench_receipts(int32_t night, const bench_sales *sales) {
    venue_money_hour *bucket = &night_slot(night)->hours[sales->lane][sales->hour];
    bucket->receipts = (uint16_t)(bucket->receipts + sales->receipts);
    bucket->cents += (int32_t)sales->receipts * sales->cents_each;
    return bench_commit_money();
}

bool bench_final(int32_t night) {
    night_slot(night)->final = 1;
    return bench_commit_money();
}

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    bench_shift_spec spec = {event, night, 22, 0, BENCH_NIGHT_MINUTES, BENCH_BAR, person};
    return labourwatch_bench_shift(&spec);
}

bool bench_short_rest(void) {
    staff_contract ben = labourwatch_bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    bench_shift_spec next = {2, "2026-11-21", 17, 0, 300, BENCH_BAR, BENCH_BEN};
    return labourwatch_bench_put(&ben) && night_shift(1, "2026-11-20", BENCH_BEN) && labourwatch_bench_shift(&next);
}

bool bench_unstaffed_final_night(void) {
    bench_sales sales = {VENUE_MONEY_LANE_BAR, BENCH_H_2300, 30, 900};
    int32_t night = labourwatch_bench_day("2026-11-19");
    return bench_role(BENCH_BAR, STAFF_ROLE_BAR) && night_shift(3, "2026-11-19", BENCH_DIA) &&
           labourwatch_bench_receipts(night, &sales) && bench_final(night);
}
