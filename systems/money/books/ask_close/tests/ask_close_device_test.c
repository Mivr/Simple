#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_close/tests/ask_close_bench.h"

enum { LAST_OF_DECEMBER = 20818, LAST_OF_MARCH = 20908 };

static const char zsum_on_bar[] =
    "{\"device\":\"bar-a\",\"month\":\"2026-11\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":1},"
    "\"first_z\":1,\"last_z\":1,\"z_count\":1}";

static bool sends_device(const char *arguments, const books_monthend_set_device *request) {
    ask_bench_record record = {.fixed = request, .fixed_bytes = sizeof *request};
    return ask_bench_sends(ASK_CLOSE_SET_DEVICE, arguments, BOOKS_MONTHEND_SET_DEVICE, &record);
}

static bool sends_report(const char *arguments, const books_monthend_submit_fiscal_report *request) {
    ask_bench_record record = {.fixed = request, .fixed_bytes = sizeof *request};
    return ask_bench_sends(ASK_CLOSE_REPORT, arguments, BOOKS_MONTHEND_SUBMIT_FISCAL_REPORT, &record);
}

static bool refuses(uint16_t tool, const char *arguments, const books_answered *fields, const char *tail) {
    books_answered answered = *fields;
    answered.outcome = BOOKS_OUTCOME_REFUSED;
    return ask_bench_answers(tool, arguments, &answered, tail) && ask_close_ask_bench_outputs() == 1u;
}

static books_answered device_refusal(uint8_t device, uint8_t refusal, uint32_t subject) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.device = device;
    answered.added = device == 0u ? 1u : 0u;
    answered.refusal = refusal;
    answered.subject = subject;
    return answered;
}

static void put_text(char *field, uint8_t *length, const char *text) {
    *length = (uint8_t)strlen(text);
    memcpy(field, text, *length);
}

static void t_a_device_changes_only_what_may_change(ctest_t *test) {
    books_monthend_set_device request = ask_bench_change_of(1, BOOKS_DEVICE_GIVEN_LABEL);
    books_answered fixed = device_refusal(1, 0, 0);
    CHECK(test, ask_close_ask_bench_seeded());
    put_text(request.label, &request.label_len, "bar-main");
    CHECK(test, sends_device("{\"device\":\"bar-a\",\"label\":\"bar-main\"}", &request));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"serial\":\"QB999\"}",
                                  "device: give label, pos_register, from_date or to_date to change."));
    fixed.reason = BOOKS_FISCAL_REJECT_FIXED;
    CHECK(test, refuses(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"bar-main\",\"serial\":\"qb999\"}", &fixed,
                        NULL));
    CHECK(test, refuses(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"bar-main\",\"mirror\":\"none\"}", &fixed,
                        NULL));
    CHECK(test, refuses(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"bar-main\",\"fiscal_memory\":\"\"}",
                        &fixed, NULL));
    fixed = device_refusal(1, ASK_CLOSE_REFUSAL_LABEL_TAKEN, 2);
    CHECK(test, refuses(ASK_CLOSE_SET_DEVICE, "{\"device\":\"1\",\"label\":\"gate-b\"}", &fixed, "gate-b"));
    request = ask_bench_change_of(2, BOOKS_DEVICE_GIVEN_TO);
    request.to_day = LAST_OF_DECEMBER;
    CHECK(test, sends_device("{\"device\":\"gate-b\",\"to_date\":\"2026-12-31\"}", &request));
    request.to_day = 0;
    CHECK(test, sends_device("{\"device\":\"gate-b\",\"to_date\":\"\"}", &request));
}

static void t_held_codes_may_be_given_again(ctest_t *test) {
    books_monthend_set_device request = ask_bench_change_of(1, BOOKS_DEVICE_GIVEN_FROM);
    CHECK(test, ask_close_ask_bench_seeded());
    request.from_day = ASK_BENCH_GATE_FROM;
    request.vendor = BOOKS_VENDOR_DAISY;
    request.mirror = BOOKS_MIRROR_POS;
    put_text(request.serial, &request.serial_len, "QB000017");
    put_text(request.memory, &request.memory_len, "77000017");
    CHECK(test, sends_device("{\"device\":\"1\",\"vendor\":\"daisy\",\"mirror\":\"pos\",\"serial\":\"qb000017\","
                             "\"fiscal_memory\":\"77000017\",\"from_date\":\"2026-03-01\"}",
                             &request));
    request = ask_bench_change_of(1, BOOKS_DEVICE_GIVEN_POS_REGISTER);
    request.pos_register = 9;
    CHECK(test, sends_device("{\"device\":\"1\",\"pos_register\":9}", &request));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_SET_DEVICE, "{\"device\":\"2\",\"pos_register\":9}",
                                  "pos_register: not with mirror none."));
}

static void t_a_new_device_needs_its_fields_and_a_free_serial(ctest_t *test) {
    books_answered taken = device_refusal(0, ASK_CLOSE_REFUSAL_SERIAL_TAKEN, 2);
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_SET_DEVICE, "{\"label\":\"bar-9\"}", "vendor: required."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_SET_DEVICE, "{\"vendor\":\"daisy\"}", "label: required."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_SET_DEVICE, "{\"label\":\"bar-9\",\"vendor\":\"daisy\",\"register\":\"bar\","
                                                        "\"mirror\":\"none\",\"serial\":\"Q1\"}",
                                  "from_date: required."));
    CHECK(test, refuses(ASK_CLOSE_SET_DEVICE, "{\"label\":\"bar-9\",\"vendor\":\"daisy\",\"register\":\"bar\","
                                              "\"mirror\":\"none\",\"serial\":\"QD000029\",\"from_date\":\"2026-12-01\"}",
                        &taken, "QD000029"));
    taken = device_refusal(0, ASK_CLOSE_REFUSAL_LABEL_TAKEN, 1);
    CHECK(test, refuses(ASK_CLOSE_SET_DEVICE, "{\"label\":\"bar-a\",\"vendor\":\"daisy\",\"register\":\"bar\","
                                              "\"mirror\":\"none\",\"serial\":\"QD000029\",\"from_date\":\"2026-12-01\"}",
                        &taken, "bar-a"));
}

static void t_a_serial_is_free_after_its_last_day(ctest_t *test) {
    books_monthend_set_device request = ask_bench_change_of(0, BOOKS_DEVICE_GIVEN_LABEL | BOOKS_DEVICE_GIVEN_FROM);
    CHECK(test, ask_close_ask_bench_seeded());
    ask_bench_world().fiscal->devices[1].to_day = ASK_BENCH_DECEMBER - 1;
    request.vendor = BOOKS_VENDOR_DATECS;
    request.register_kind = BOOKS_REGISTER_DOOR;
    request.mirror = BOOKS_MIRROR_NONE;
    request.from_day = ASK_BENCH_DECEMBER;
    put_text(request.label, &request.label_len, "gate-c");
    put_text(request.serial, &request.serial_len, "QD000029");
    CHECK(test, sends_device("{\"label\":\"gate-c\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"none\","
                             "\"serial\":\"QD000029\",\"fiscal_memory\":\"\",\"from_date\":\"2026-12-01\"}",
                             &request));
    request.given |= BOOKS_DEVICE_GIVEN_POS_REGISTER | BOOKS_DEVICE_GIVEN_TO;
    request.mirror = BOOKS_MIRROR_POS;
    request.pos_register = 7;
    request.to_day = LAST_OF_MARCH;
    put_text(request.memory, &request.memory_len, "AB12");
    CHECK(test, sends_device("{\"label\":\"gate-c\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"pos\","
                             "\"pos_register\":7,\"serial\":\"QD000029\",\"fiscal_memory\":\"ab12\","
                             "\"from_date\":\"2026-12-01\",\"to_date\":\"2027-03-31\"}",
                             &request));
}

static void t_a_serial_is_free_before_its_first_day(ctest_t *test) {
    books_monthend_set_device request = ask_bench_change_of(0, BOOKS_DEVICE_GIVEN_LABEL | BOOKS_DEVICE_GIVEN_FROM);
    CHECK(test, ask_close_ask_bench_seeded());
    request.given |= BOOKS_DEVICE_GIVEN_TO;
    request.vendor = BOOKS_VENDOR_DATECS;
    request.register_kind = BOOKS_REGISTER_DOOR;
    request.mirror = BOOKS_MIRROR_NONE;
    request.from_day = ASK_BENCH_BAR_FROM;
    request.to_day = ASK_BENCH_GATE_FROM - 1;
    put_text(request.label, &request.label_len, "gate-early");
    put_text(request.serial, &request.serial_len, "QD000029");
    CHECK(test, sends_device("{\"label\":\"gate-early\",\"vendor\":\"datecs\",\"register\":\"door\",\"mirror\":\"none\","
                             "\"serial\":\"QD000029\",\"from_date\":\"2025-05-01\",\"to_date\":\"2026-02-28\"}",
                             &request));
}

static void t_reports_refuse_with_the_contract_words(ctest_t *test) {
    books_answered printed;
    memset(&printed, 0, sizeof printed);
    printed.refusal = ASK_CLOSE_REFUSAL_PRINTED_ONLY;
    printed.device = 1;
    printed.report = BOOKS_REPORT_PAYMENTS;
    printed.report_source = BOOKS_REPORT_ZSUM;
    printed.month_day = ASK_BENCH_NOVEMBER;
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, refuses(ASK_CLOSE_REPORT, zsum_on_bar, &printed, NULL));
}

static void t_a_printed_report_carries_its_figures(ctest_t *test) {
    books_monthend_submit_fiscal_report request = ask_bench_report_of(1, BOOKS_REPORT_PAYMENTS, ASK_BENCH_NOVEMBER);
    CHECK(test, ask_close_ask_bench_seeded());
    request.file = ASK_BENCH_FILES;
    request.amounts[0] = 10000;
    request.amounts[3] = 10010;
    request.figures_given = 9;
    request.review = 1;
    CHECK(test, sends_report("{\"device\":\"bar-a\",\"kind\":\"payments\",\"figures\":{\"cash\":100,\"total\":100.10},"
                             "\"file_id\":40,\"review\":[\"cash\"],\"checked\":false}",
                             &request));
}

static void t_a_summed_vat_report_carries_its_rates(ctest_t *test) {
    books_monthend_submit_fiscal_report request = ask_bench_report_of(2, BOOKS_REPORT_VAT, ASK_BENCH_OCTOBER);
    CHECK(test, ask_close_ask_bench_seeded());
    request.source = BOOKS_REPORT_ZSUM;
    request.currency = ASK_CLOSE_LEV;
    request.amounts[1] = 123450;
    request.amounts[4] = -25;
    request.rates[1] = 2000;
    request.rates[2] = 900;
    request.figures_given = 210;
    request.flags = BOOKS_REPORT_CHECKED | BOOKS_REPORT_OTHER_GROUPS;
    request.first_z = 11;
    request.last_z = 40;
    request.z_count = 30;
    request.review = 0x12;
    CHECK(test, sends_report("{\"device\":\"gate-b\",\"month\":\"2026-10\",\"kind\":\"vat\",\"source\":\"zsum\","
                             "\"currency\":\"BGN\",\"figures\":{\"group_b\":1234.5,\"vat\":-0.25,\"rate_b\":\"20.00\","
                             "\"rate_v\":\"9.00\"},\"other_groups\":true,\"first_z\":11,\"last_z\":40,\"z_count\":30,"
                             "\"review\":[\"vat\",\"group_b\"],\"checked\":true}",
                             &request));
}

static void t_report_counters_reach_their_limits(ctest_t *test) {
    books_monthend_submit_fiscal_report request = ask_bench_report_of(2, BOOKS_REPORT_PAYMENTS, ASK_BENCH_NOVEMBER);
    CHECK(test, ask_close_ask_bench_seeded());
    request.first_z = UINT32_MAX;
    request.last_z = UINT32_MAX;
    request.z_count = 1;
    request.amounts[2] = -10000000000;
    request.amounts[4] = 10000000000;
    request.figures_given = 20;
    CHECK(test, sends_report("{\"device\":\"2\",\"kind\":\"payments\",\"first_z\":4294967295,\"last_z\":4294967295,"
                             "\"z_count\":1,\"figures\":{\"other\":-100000000,\"storno\":100000000.00}}",
                             &request));
    request = ask_bench_report_of(2, BOOKS_REPORT_PAYMENTS, ASK_BENCH_NOVEMBER);
    request.z_count = UINT8_MAX;
    CHECK(test, sends_report("{\"device\":\"2\",\"kind\":\"payments\",\"last_z\":0,\"z_count\":255,\"first_z\":0,"
                             "\"review\":[]}",
                             &request));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"2\",\"kind\":\"payments\",\"last_z\":5,\"z_count\":7}",
                                  "z_count: give at most last_z - first_z + 1."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"2\",\"kind\":\"payments\",\"figures\":{\"cash\":100000000.01}}",
                                  "figures.cash: give an amount with at most two decimals, at most 100000000 in size."));
}

CTEST_SUITE("ask_close_device", {"a_device_changes_only_what_may_change", t_a_device_changes_only_what_may_change},
            {"held_codes_may_be_given_again", t_held_codes_may_be_given_again},
            {"a_new_device_needs_its_fields_and_a_free_serial", t_a_new_device_needs_its_fields_and_a_free_serial},
            {"a_serial_is_free_after_its_last_day", t_a_serial_is_free_after_its_last_day},
            {"a_serial_is_free_before_its_first_day", t_a_serial_is_free_before_its_first_day},
            {"reports_refuse_with_the_contract_words", t_reports_refuse_with_the_contract_words},
            {"a_printed_report_carries_its_figures", t_a_printed_report_carries_its_figures},
            {"a_summed_vat_report_carries_its_rates", t_a_summed_vat_report_carries_its_rates},
            {"report_counters_reach_their_limits", t_report_counters_reach_their_limits})
