#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/venue/staff/view_report/tests/view_report_fuzz.h"

enum { POOL = 8, DAYS = 9 };

static const char *const names[POOL] = {"", "Alex Example", "Sam", "\x01\x7F\xFF;", "Velvet", "a b", "NNNNNNNNNNNNNNNNNNNNNNNN", "\xD0\x98\xD0\xB2"};
static const char *const nights[DAYS] = {"2026-10-24", "2026-11-04", "2026-11-05", "2026-11-06", "2026-11-07",
                                         "2026-11-12", "2026-11-30", "2026-12-01", "2026-12-02"};
static const uint32_t person_pool[] = {0, 1, 2, 3, 4, 5, 6, 99, UINT32_MAX};
static const int32_t day_pool[] = {0, 1, -1, 10956, 10957, 20454, 47481, 47482, INT32_MAX, INT32_MIN};

uint32_t vf_draw(vf_source *source, uint32_t bound) {
    source->state ^= source->state << 13;
    source->state ^= source->state >> 7;
    source->state ^= source->state << 17;
    return (uint32_t)(source->state >> 11) % bound;
}

static void build_people(vf_source *source) {
    for (uint32_t number = 1; number <= 5u; number++) (void)vr_person(number, names[vf_draw(source, POOL)]);
    if (vf_draw(source, 8) == 0u) vr_people()->n_people = vf_draw(source, 2) == 0u ? 100000u : 3u;
    for (uint8_t number = 1; number <= 4u; number++) {
        if (vf_draw(source, 5) != 0u) (void)vr_position(number, names[1u + vf_draw(source, POOL - 1u)]);
        if (vf_draw(source, 3) == 0u) (void)vr_role(number, (uint8_t)vf_draw(source, 4));
    }
}

static void build_contracts(vf_source *source) {
    for (unsigned index = 0; index < 4u; index++) {
        staff_contract contract = vr_contract(1u + vf_draw(source, 5), (uint8_t)(1u + vf_draw(source, 4)), "2026-10-01",
                                              (uint16_t)(vf_draw(source, 4) * 120u));
        contract.reference_months = (uint8_t)vf_draw(source, 3);
        contract.period_start_day = contract.reference_months == 0u ? 0 : vr_day("2026-11-01");
        contract.flags = (uint8_t)vf_draw(source, 2);
        if (vf_draw(source, 4) == 0u) contract.end_day = vr_day("2026-11-20");
        (void)vr_put(&contract);
    }
}

static void build_shifts(vf_source *source) {
    unsigned count = vf_draw(source, 9);
    for (unsigned index = 0; index < count; index++) {
        vr_shift_spec spec = {1u + index, nights[vf_draw(source, DAYS)], (int)(8u + vf_draw(source, 16)), (int)vf_draw(source, 4) * 15,
                              (int)(60u + vf_draw(source, 10) * 60u), (uint8_t)(1u + vf_draw(source, 4)), person_pool[vf_draw(source, 7)],
                              vf_draw(source, 3) != 0u};
        (void)vr_shift(&spec);
    }
}

static void build_money(vf_source *source) {
    unsigned count = vf_draw(source, 12);
    for (unsigned index = 0; index < count; index++) {
        vr_cell cell = {(uint8_t)vf_draw(source, 2), vf_draw(source, 24)};
        (void)vr_figures(vr_day(nights[vf_draw(source, DAYS)]), cell, 1u + vf_draw(source, 70), (int32_t)(vf_draw(source, 5) * 1500u));
    }
    if (vf_draw(source, 3) == 0u) (void)vr_device((uint8_t)(1u + vf_draw(source, 3)), vr_day("2026-10-01"), names[vf_draw(source, POOL)]);
}

static void build_approval(vf_source *source) {
    if (vf_draw(source, 3) != 0u) return;
    vr_set_now(vr_local("2026-10-28", 18, 0));
    (void)vr_approve(vr_month("2026-11"), person_pool[vf_draw(source, 6)], (uint8_t)vf_draw(source, 2));
    vr_set_now(0);
}

void vf_build_state(vf_source *source, uint8_t extremes) {
    vr_set_now(0);
    build_people(source);
    build_contracts(source);
    build_shifts(source);
    build_money(source);
    build_approval(source);
    if (extremes % 3u == 0u) vf_build_extremes(source);
}

static void extreme_contracts(vf_source *source, contracts_book *book) {
    book->n_contracts = vf_draw(source, 2) == 0u ? UINT32_MAX : 70u;
    for (unsigned index = 0; index < CONTRACTS_CAP; index += 1u + vf_draw(source, 3)) {
        staff_contract *contract = &book->contract[index];
        contract->person = person_pool[vf_draw(source, 9)];
        contract->kind = (uint8_t)vf_draw(source, 256);
        contract->start_day = day_pool[vf_draw(source, 10)];
        contract->end_day = day_pool[vf_draw(source, 10)];
        contract->period_start_day = day_pool[vf_draw(source, 10)];
        contract->daily_minutes = (uint16_t)(vf_draw(source, 3) == 0u ? UINT16_MAX : vf_draw(source, 500));
        contract->break_minutes = (uint8_t)vf_draw(source, 256);
        contract->reference_months = (uint8_t)vf_draw(source, 256);
        contract->flags = (uint8_t)vf_draw(source, 256);
    }
}

static void extreme_approvals(vf_source *source, contracts_book *book) {
    book->n_approvals = vf_draw(source, 2) == 0u ? UINT32_MAX : 300u;
    for (unsigned index = 0; index < CONTRACTS_APPROVALS_CAP; index += 1u + vf_draw(source, 7)) {
        staff_approval *approval = &book->approval[index];
        approval->month_day = day_pool[vf_draw(source, 10)];
        approval->person = person_pool[vf_draw(source, 9)];
        approval->shifts = vf_draw(source, 2) == 0u ? UINT32_MAX : vf_draw(source, 400);
        approval->minutes = UINT32_MAX;
        approval->hash = UINT64_MAX;
        approval->late = (uint8_t)vf_draw(source, 256);
    }
    book->n_rows = UINT32_MAX;
}

static void extreme_places(vf_source *source) {
    staff_shift_row extreme = {.position = 255, .slot = 255, .flags = 255, .person = UINT32_MAX, .pay_cents = INT32_MAX,
                               .start_offset = INT16_MAX, .end_offset = INT16_MIN};
    venue_calendar_entry *entry = &vr_calendar()->events[0];
    entry->used = 1;
    entry->core.start_utc = vf_draw(source, 2) == 0u ? INT64_MIN : INT64_MAX;
    entry->core.end_utc = vf_draw(source, 2) == 0u ? INT64_MAX : INT64_MIN;
    memset(entry->core.event_id, 0xE7, STAFF_ID_BYTES);
    memcpy(extreme.event, entry->core.event_id, STAFF_ID_BYTES);
    extreme.person = person_pool[1u + vf_draw(source, 5)];
    extreme.position = (uint8_t)(1u + vf_draw(source, 4));
    extreme.slot = 1;
    (void)vr_fold(STAFF_SHIFTS_ROW_SET, &extreme, sizeof extreme);
}

static void extreme_money(vf_source *source) {
    venue_money_money *money = vr_money();
    money->n_nights = vf_draw(source, 2) == 0u ? UINT32_MAX : VENUE_MONEY_NIGHTS_CAP + 5u;
    money->n_devices = vf_draw(source, 2) == 0u ? UINT32_MAX : 12u;
    for (unsigned index = 0; index < 4u; index++) {
        money->night[index].night = day_pool[vf_draw(source, 10)];
        money->night[index].hours[1][vf_draw(source, 24)] = (venue_money_hour){.receipts = UINT16_MAX, .cents = INT32_MIN};
    }
    money->device[0].label_len = UINT8_MAX;
    money->device[0].mirror = BOOKS_MIRROR_NONE;
    money->device[0].register_kind = (uint8_t)(1u + vf_draw(source, 3));
    money->device[0].to_day = day_pool[vf_draw(source, 10)];
}

void vf_build_extremes(vf_source *source) {
    extreme_contracts(source, vr_book());
    extreme_approvals(source, vr_book());
    extreme_places(source);
    extreme_money(source);
}
