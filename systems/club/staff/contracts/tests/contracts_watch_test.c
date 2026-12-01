#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/club/staff/contracts/tests/cfx.h"

enum { NIGHT_MINUTES = 480, H_2300 = 11, WEEK_AT = 4, RULE_AT = 8 };

static bool night_shift(unsigned event, const char *night, uint32_t person) {
    cfx_shift_t record = {event, night, 22, 0, NIGHT_MINUTES, CFX_BAR, person, true};
    return cfx_shift(&record);
}

static bool short_rest(void) {
    contracts_contract_t ben = cfx_summarised(CFX_BEN, "2026-10-15", "2026-11");
    cfx_shift_t next = {2, "2026-11-21", 17, 0, 300, CFX_BAR, CFX_BEN, true};
    return cfx_put(&ben) && night_shift(1, "2026-11-20", CFX_BEN) && cfx_shift(&next);
}

static bool unstaffed_final_night(void) {
    return cfx_role(CFX_BAR, CONTRACTS_ROLE_BAR) && night_shift(3, "2026-11-19", CFX_DIA) &&
           cfx_receipts(cfx_day("2026-11-19"), SALES_REG_BAR, H_2300, 30, 900) &&
           cfx_final_up_to(cfx_at("2026-11-23", 12, 0));
}

static const notify_record_t *record(uint32_t notification) {
    return notify_get(cfx_notify(), notification);
}

static bool titled(uint32_t notification, const char *text) {
    core_str_t title = notify_title(record(notification));
    return title.len == strlen(text) && memcmp(title.ptr, text, title.len) == 0;
}

static uint32_t subject_word(uint32_t notification, size_t offset) {
    const uint8_t *subject = record(notification)->subject;
    return (uint32_t)subject[offset] | (uint32_t)subject[offset + 1] << 8 | (uint32_t)subject[offset + 2] << 16 |
           (uint32_t)subject[offset + 3] << 24;
}

static bool tick_on(const char *day) {
    return cfx_tick(cfx_at(day, 12, 30));
}

static void t_a_blocking_finding_of_the_last_14_nights_raises_once(ctest_t *test) {
    CHECK(test, cfx_open() && short_rest());
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
    CHECK_EQ_U64(test, record(1)->kind, NOTIFY_KIND_LABOUR_FINDING);
    CHECK(test, titled(1, "Labour rule 2 2026-11-21"));
    CHECK_EQ_U64(test, subject_word(1, 0), CFX_BEN);
    CHECK_EQ_U64(test, subject_word(1, WEEK_AT), (uint32_t)eutime_week_monday(cfx_day("2026-11-21")));
    CHECK_EQ_U64(test, record(1)->subject[RULE_AT], CONTRACTS_RULE_REST_SHORT);
    CHECK_EQ_I64(test, record(1)->night, cfx_day("2026-11-21"));
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
}

static void t_a_finding_older_than_14_nights_raises_nothing(ctest_t *test) {
    CHECK(test, cfx_open() && short_rest());
    CHECK(test, tick_on("2026-12-06"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 0);
}

static void t_the_next_months_schedule_is_asked_for_from_the_25th(ctest_t *test) {
    CHECK(test, cfx_open());
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 0);
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
    CHECK_EQ_U64(test, record(1)->kind, NOTIFY_KIND_SCHEDULE_UNAPPROVED);
    CHECK(test, titled(1, "Schedule 2026-12 not approved"));
    CHECK_EQ_U64(test, subject_word(1, 0), (uint32_t)cfx_month("2026-12"));
    CHECK(test, tick_on("2026-11-26"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
}

static void t_an_approved_next_month_is_not_asked_for(ctest_t *test) {
    contracts_row_t row = cfx_row(cfx_at("2026-12-04", 22, 0), NIGHT_MINUTES, CFX_BEN, CFX_BAR, 1);
    CHECK(test, cfx_open());
    CHECK_EQ_U64(test, cfx_stage(cfx_month("2026-12"), &row, 1), CFX_ACCEPTED);
    CHECK_EQ_U64(test, cfx_approve_now(cfx_month("2026-12"), cfx_at("2026-11-20", 12, 0)), CFX_ACCEPTED);
    CHECK(test, tick_on("2026-11-27"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 0);
}

static void t_a_final_night_that_fails_the_staffing_rule_raises_once(ctest_t *test) {
    CHECK(test, cfx_open() && unstaffed_final_night());
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
    CHECK_EQ_U64(test, record(1)->kind, NOTIFY_KIND_COVERAGE);
    CHECK(test, titled(1, "Staffing 2026-11-19"));
    CHECK_EQ_U64(test, subject_word(1, 0), (uint32_t)cfx_day("2026-11-19"));
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
}

static void t_a_night_that_is_not_final_raises_no_staffing_notice(ctest_t *test) {
    CHECK(test, cfx_open() && cfx_role(CFX_BAR, CONTRACTS_ROLE_BAR));
    CHECK(test, cfx_receipts(cfx_day("2026-11-19"), SALES_REG_BAR, H_2300, 30, 900));
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 0);
}

static void t_a_staffed_night_raises_nothing(ctest_t *test) {
    contracts_contract_t owner = cfx_contract(CFX_ANA, CONTRACTS_OWNER, "2025-03-01", 0);
    CHECK(test, cfx_open() && cfx_put(&owner) && cfx_role(CFX_BAR, CONTRACTS_ROLE_BAR));
    CHECK(test, night_shift(3, "2026-11-19", CFX_ANA));
    CHECK(test, cfx_receipts(cfx_day("2026-11-19"), SALES_REG_BAR, H_2300, 30, 900));
    CHECK(test, cfx_final_up_to(cfx_at("2026-11-23", 12, 0)));
    CHECK(test, tick_on("2026-11-24"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 0);
}

static void t_each_tick_raises_at_most_one_notice_in_order(ctest_t *test) {
    CHECK(test, cfx_open() && short_rest() && unstaffed_final_night());
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 1);
    CHECK_EQ_U64(test, record(1)->kind, NOTIFY_KIND_LABOUR_FINDING);
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 2);
    CHECK_EQ_U64(test, record(2)->kind, NOTIFY_KIND_SCHEDULE_UNAPPROVED);
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 3);
    CHECK_EQ_U64(test, record(3)->kind, NOTIFY_KIND_COVERAGE);
    CHECK(test, tick_on("2026-11-25"));
    CHECK_EQ_U64(test, notify_count(cfx_notify()), 3);
}

CTEST_SUITE("contracts_watch",
    {"a_blocking_finding_of_the_last_14_nights_raises_once", t_a_blocking_finding_of_the_last_14_nights_raises_once},
    {"a_finding_older_than_14_nights_raises_nothing", t_a_finding_older_than_14_nights_raises_nothing},
    {"the_next_months_schedule_is_asked_for_from_the_25th", t_the_next_months_schedule_is_asked_for_from_the_25th},
    {"an_approved_next_month_is_not_asked_for", t_an_approved_next_month_is_not_asked_for},
    {"a_final_night_that_fails_the_staffing_rule_raises_once",
     t_a_final_night_that_fails_the_staffing_rule_raises_once},
    {"a_night_that_is_not_final_raises_no_staffing_notice", t_a_night_that_is_not_final_raises_no_staffing_notice},
    {"a_staffed_night_raises_nothing", t_a_staffed_night_raises_nothing},
    {"each_tick_raises_at_most_one_notice_in_order", t_each_tick_raises_at_most_one_notice_in_order})
