#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/labourwatch/tests/labourwatch_fuzz.h"

enum { EVENT_MARK = 0xE5, PACKED_BYTES = 64, MINUTE = 60 };

typedef struct world_shift {
    unsigned event;
    const char *day;
    int hour;
    int minutes;
    uint32_t person;
} world_shift;

static const world_shift world_shifts[] = {
    {1, "2026-11-20", 22, 480, BENCH_BEN}, {2, "2026-11-21", 17, 300, BENCH_BEN},
    {3, "2026-11-14", 22, 480, BENCH_CAI}, {4, "2026-11-15", 17, 300, BENCH_CAI},
    {5, "2026-11-19", 22, 480, BENCH_DIA}, {6, "2026-11-12", 22, 480, BENCH_DIA},
    {7, "2026-12-15", 22, 480, BENCH_BEN}, {8, "2026-12-16", 17, 300, BENCH_BEN},
};

static const char *const world_nights[] = {"2000-01-03", "2026-11-12", "2026-11-19", "2026-12-04", "2026-12-12"};

static void world_event_id(uint8_t identity[STAFF_ID_BYTES], unsigned number) {
    memset(identity, 0, STAFF_ID_BYTES);
    identity[0] = EVENT_MARK;
    identity[1] = (uint8_t)number;
}

static bool world_shift_put(const world_shift *shift) {
    venue_calendar_calendar *calendar = direct_calendar();
    venue_calendar_entry *entry = &calendar->events[calendar->n_events++];
    int64_t start_utc = labourwatch_bench_at(shift->day, shift->hour, 0);
    staff_shift_row row = {.position = BENCH_BAR, .slot = 1, .person = shift->person,
                           .flags = STAFF_ROW_ADDED | STAFF_ROW_TIMES_FIXED, .pay_cents = STAFF_PAY_NONE};
    entry->used = 1;
    entry->core.start_utc = start_utc;
    entry->core.end_utc = start_utc + (int64_t)shift->minutes * MINUTE;
    entry->core.brand = 1;
    entry->core.status = 1;
    entry->core.kind = 1;
    world_event_id(entry->core.event_id, shift->event);
    world_event_id(row.event, shift->event);
    return labourwatch_direct_fold(&shifts_module, STAFF_SHIFTS_ROW_SET, &row, sizeof row);
}

static bool world_people(void) {
    staff_position bar = {.position = BENCH_BAR, .pay_cents = 5000, .name = "Bar"};
    staff_contract ben = labourwatch_bench_summarised(BENCH_BEN, "2026-10-15", "2026-11");
    staff_contract cai = labourwatch_bench_summarised(BENCH_CAI, "2026-10-15", "2026-11");
    staff_role role = {.position = BENCH_BAR, .role = STAFF_ROLE_BAR};
    ben.contract = 1;
    cai.contract = 2;
    return labourwatch_direct_fold(&shifts_module, STAFF_SHIFTS_POSITION_SET, &bar, sizeof bar) &&
           labourwatch_direct_fold(&contracts_module, STAFF_CONTRACTS_CONTRACT_SET, &ben, sizeof ben) &&
           labourwatch_direct_fold(&contracts_module, STAFF_CONTRACTS_CONTRACT_SET, &cai, sizeof cai) &&
           labourwatch_direct_fold(&contracts_module, STAFF_CONTRACTS_ROLE_SET, &role, sizeof role);
}

static bool world_approval(void) {
    _Alignas(8) unsigned char packed[PACKED_BYTES];
    int32_t month = labourwatch_bench_month("2027-01");
    staff_planned planned = {.month_day = month, .index = 0, .row_count = 1};
    staff_schedule_row row = {.start_utc = labourwatch_bench_at("2027-01-08", 22, 0), .person = BENCH_BEN, .position = BENCH_BAR,
                              .slot = 1};
    staff_approval approval = {.hash = 1, .month_day = month, .person = BENCH_ANA, .shifts = 1, .minutes = MINUTE};
    row.end_utc = row.start_utc + (int64_t)MINUTE * MINUTE;
    memcpy(packed, &planned, sizeof planned);
    memcpy(packed + sizeof planned, &row, sizeof row);
    return labourwatch_direct_fold(&contracts_module, STAFF_CONTRACTS_PLANNED_SET, packed, sizeof planned + sizeof row) &&
           labourwatch_direct_fold(&contracts_module, STAFF_CONTRACTS_APPROVED, &approval, sizeof approval);
}

static void world_money(void) {
    venue_money_money *money = direct_money();
    for (uint32_t index = 0; index < sizeof world_nights / sizeof world_nights[0]; index++) {
        venue_money_night *night = &money->night[money->n_nights++];
        night->night = labourwatch_bench_day(world_nights[index]);
        night->final = index == 3u ? 0u : 1u;
        night->hours[VENUE_MONEY_LANE_BAR][BENCH_H_2300].receipts = (uint16_t)(30u + index * 40u);
        night->hours[VENUE_MONEY_LANE_BAR][BENCH_H_2300].cents = (int32_t)(30u + index * 40u) * 900;
    }
}

bool fuzz_world_build(void) {
    evwire_report report;
    bool built;
    if (labourwatch_direct_open(&report) != EVPLAN_OK || direct_instance() == NULL) return false;
    built = world_people() && world_approval();
    for (uint32_t index = 0; built && index < sizeof world_shifts / sizeof world_shifts[0]; index++) {
        built = world_shift_put(&world_shifts[index]);
    }
    world_money();
    return built;
}

void fuzz_world_subject(uint8_t choice, uint16_t *kind, uint8_t subject[NOTIFY_SUBJECT_BYTES]) {
    static const char *const nights[] = {"2026-11-12", "2026-11-19", "2026-12-12", "2026-11-21"};
    contracts_finding finding = {.night = labourwatch_bench_day("2026-11-21"), .person = BENCH_BEN,
                                 .rule = CONTRACTS_RULE_REST_SHORT};
    if (choice % 4u == 1u) finding = (contracts_finding){.night = labourwatch_bench_day("2026-11-15"), .person = BENCH_CAI,
                                                         .rule = CONTRACTS_RULE_REST_SHORT};
    if (choice % 4u == 2u) finding.night = labourwatch_bench_day("2026-12-16");
    *kind = NOTIFY_KIND_LABOUR_FINDING;
    labourwatch_finding_subject(&finding, subject);
    if (choice / 4u % 3u == 1u) {
        *kind = NOTIFY_KIND_COVERAGE;
        labourwatch_day_subject(labourwatch_bench_day(nights[choice % 4u]), subject);
    }
    if (choice / 4u % 3u == 2u) {
        *kind = NOTIFY_KIND_SCHEDULE_UNAPPROVED;
        labourwatch_day_subject(choice % 2u == 0u ? labourwatch_bench_month("2026-12") : labourwatch_bench_month("2027-01"), subject);
    }
}
