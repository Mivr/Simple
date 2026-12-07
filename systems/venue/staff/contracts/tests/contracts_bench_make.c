#include <stdbool.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/venue/staff/contracts/tests/contracts_bench.h"

staff_contract bench_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes) {
    staff_contract contract = {.kind = kind, .person = person, .start_day = contracts_bench_day(start_day),
                               .daily_minutes = daily_minutes};
    if (kind == STAFF_KIND_PART_TIME || kind == STAFF_KIND_FULL_TIME) {
        contract.register_day = contract.start_day;
        contract.medical_day = contract.start_day;
        contract.break_minutes = BENCH_BREAK;
    }
    return contract;
}

staff_contract bench_summarised(uint32_t person, const char *start_day, const char *period_month) {
    staff_contract contract = bench_contract(person, STAFF_KIND_PART_TIME, start_day, BENCH_PART_DAILY);
    contract.reference_months = 1;
    contract.period_start_day = contracts_bench_month(period_month);
    contract.flags = CONTRACTS_NIGHT_WORKER;
    return contract;
}

size_t bench_findings(const char *from_day, const char *to_day, contracts_finding *out) {
    contracts_world world = contracts_bench_world();
    contracts_range range = {contracts_bench_day(from_day), contracts_bench_day(to_day)};
    contracts_found found = {.items = out, .cap = BENCH_FINDINGS_CAP};
    size_t written = contracts_findings(&world, &range, &found);
    return written == found.matched ? written : 0;
}

size_t bench_count_rule(const contracts_finding *found, size_t count, uint8_t rule) {
    size_t total = 0;
    for (size_t index = 0; index < count; index++) {
        if (found[index].rule == rule) total++;
    }
    return total;
}

const contracts_finding *bench_rule(const contracts_finding *found, size_t count, uint8_t rule) {
    for (size_t index = 0; index < count; index++) {
        if (found[index].rule == rule) return &found[index];
    }
    return NULL;
}

staff_schedule_row contracts_bench_row(int64_t start_utc, int32_t minutes, uint32_t person, bench_place place) {
    staff_schedule_row row = {.start_utc = start_utc, .end_utc = start_utc + (int64_t)minutes * 60,
                              .person = person, .position = place.position, .slot = place.slot};
    return row;
}

uint8_t bench_late_of(int32_t month_day, int64_t decided_s) {
    return eutime_local_day(decided_s, CONTRACTS_UTC_OFFSET_S) >= month_day ? 1u : 0u;
}

static uint64_t mix(uint64_t hash, uint64_t value, int bytes) {
    for (int index = 0; index < bytes; index++) hash = (hash ^ (uint8_t)(value >> (8 * index))) * 1099511628211u;
    return hash;
}

uint64_t bench_hash(const staff_schedule_row *rows, uint16_t count) {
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

bench_approval bench_approval_of(int32_t month_day, const staff_schedule_row *rows, uint16_t count) {
    bench_approval approval = {.rows = rows, .decided_s = BENCH_NOW};
    approval.request = (staff_approve){.call = contracts_bench_call(STAFF_TOOL_APPROVE_SCHEDULE),
                                       .hash = bench_hash(rows, count), .month_day = month_day,
                                       .shifts = count, .row_count = count};
    approval.request.late = bench_late_of(month_day, approval.decided_s);
    return approval;
}

uint8_t bench_stage_and_approve(int32_t month_day, const staff_schedule_row *rows, uint16_t count, int64_t decided_s) {
    bench_approval approval = bench_approval_of(month_day, rows, count);
    approval.decided_s = decided_s;
    approval.request.late = bench_late_of(month_day, decided_s);
    return contracts_bench_verdict(bench_send_approve(&approval));
}

static venue_money_night *night_slot(int32_t night) {
    venue_money_money *money = bench_money_to_change();
    uint32_t place = 0;
    while (place < money->n_nights && money->night[place].night < night) place++;
    if (place < money->n_nights && money->night[place].night == night) return &money->night[place];
    memmove(&money->night[place + 1], &money->night[place], (money->n_nights - place) * sizeof money->night[0]);
    memset(&money->night[place], 0, sizeof money->night[0]);
    money->night[place].night = night;
    money->n_nights++;
    return &money->night[place];
}

bool contracts_bench_receipts(int32_t night, bench_hour_slot cell, uint32_t count, int32_t cents_each) {
    venue_money_night *slot = night_slot(night);
    venue_money_hour *bucket = &slot->hours[cell.lane][cell.hour];
    bucket->receipts = (uint16_t)(bucket->receipts + count);
    bucket->cents += (int32_t)count * cents_each;
    return true;
}

bool bench_unmirrored_device(uint8_t reg, int32_t from_day) {
    venue_money_money *money = bench_money_to_change();
    venue_money_device *device = &money->device[money->n_devices];
    memset(device, 0, sizeof *device);
    device->device = (uint8_t)(money->n_devices + 1u);
    device->register_kind = reg;
    device->mirror = BOOKS_MIRROR_NONE;
    device->from_day = from_day;
    money->n_devices++;
    return true;
}


int32_t bench_month_after(int count) {
    int32_t month = contracts_bench_month("2026-01");
    for (int index = 0; index < count; index++) month = eutime_month_next(month);
    return month;
}

uint8_t bench_approve_many(int32_t month_day, uint16_t count) {
    static staff_schedule_row many[CONTRACTS_STAGING_CAP + 1];
    int64_t base = bench_at("2026-01-01", 22, 0) + (int64_t)(month_day - contracts_bench_month("2026-01")) * BENCH_DAY;
    for (uint16_t index = 0; index < count && index <= CONTRACTS_STAGING_CAP; index++) {
        many[index] = contracts_bench_row(base + (int64_t)index * 60, 60, BENCH_BEN, (bench_place){BENCH_BAR, 1});
    }
    return bench_stage_and_approve(month_day, many, count, bench_at("2025-12-01", 12, 0));
}
