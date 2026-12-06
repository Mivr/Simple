#ifndef SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_BENCH_H
#define SYSTEMS_VENUE_STAFF_LABOURWATCH_TESTS_LABOURWATCH_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/front/notify/catalog/notify_catalog.h"
#include "systems/venue/foreign/venue_foreign.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_money/venue_money.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/contracts/contracts.h"
#include "systems/venue/staff/labourwatch/labourwatch.h"
#include "systems/venue/staff/shifts/shifts.h"

enum {
    BENCH_SYSTEM = 1,
    BENCH_OTHER_SYSTEM = 5,
    BENCH_BAR = 1,
    BENCH_DOOR = 2,
    BENCH_BOOTH = 3,
    BENCH_ANA = 1,
    BENCH_BEN = 2,
    BENCH_CAI = 3,
    BENCH_DIA = 4,
    BENCH_HOUR = 3600,
    BENCH_DAY = 86400,
    BENCH_PART_DAILY = 240,
    BENCH_BREAK = 30,
    BENCH_NIGHT_MINUTES = 480,
    BENCH_H_2300 = 11
};

typedef struct bench_shift_spec {
    unsigned event;
    const char *night;
    int start_hour;
    int start_minute;
    int minutes;
    uint8_t position;
    uint32_t person;
} bench_shift_spec;

typedef struct bench_sales {
    uint8_t lane;
    uint8_t hour;
    uint16_t receipts;
    int32_t cents_each;
} bench_sales;

bool bench_open(void);
evtest_kit *bench_kit(void);
void bench_refusing(bool value);
const labourwatch_raises *bench_raises(void);
const contracts_book *bench_book(void);
venue_money_money *bench_money(void);
bool bench_commit_money(void);

int64_t bench_us(int64_t seconds);
int32_t bench_day(const char *text);
int32_t bench_month(const char *text);
int64_t bench_at(const char *day, int hour, int minute);
int64_t bench_noon(const char *day);

evtest_rc bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored);
bool bench_scene(void);
bool bench_shift(const bench_shift_spec *spec);
bool bench_put(const staff_contract *contract);
bool bench_role(uint8_t position, uint8_t role);
bool bench_approve(int32_t month_day, const staff_schedule_row *row);
staff_contract bench_contract(uint32_t person, uint8_t kind, const char *start_day, uint16_t daily_minutes);
staff_contract bench_summarised(uint32_t person, const char *start_day, const char *period_month);
bool bench_receipts(int32_t night, const bench_sales *sales);
bool bench_final(int32_t night);

bool bench_short_rest(void);
bool bench_unstaffed_final_night(void);

evtest_rc bench_tick(int64_t now_s);
evtest_rc bench_tick_us(int64_t time_us);
evtest_rc bench_opened(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
evtest_rc bench_rejected(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
evtest_rc bench_fold_raise(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
evtest_rc bench_fold_refused(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
evtest_rc bench_refusal(uint64_t origin_seq, uint16_t origin_system);
evtest_rc bench_open_what_was_raised(void);

uint32_t bench_count(uint16_t kind);
uint32_t bench_total(void);
bool bench_output(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload);
uint64_t bench_seq_of(uint16_t kind);
bool bench_raised(notify_raise *raise, core_str_t *title);
bool bench_raised_about(uint16_t kind, const uint8_t subject[NOTIFY_SUBJECT_BYTES]);
bool bench_titled(const char *expected);
bool bench_is(core_str_t value, const char *expected);
void bench_finding(uint32_t person, const char *night, uint8_t rule, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void bench_day_of(const char *day, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
void bench_month_of(const char *month, uint8_t subject[NOTIFY_SUBJECT_BYTES]);
uint32_t bench_word(const uint8_t subject[NOTIFY_SUBJECT_BYTES], uint32_t offset);

#endif
