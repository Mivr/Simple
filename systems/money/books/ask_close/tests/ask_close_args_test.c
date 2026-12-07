#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "systems/money/books/ask_close/tests/ask_close_bench.h"

typedef struct arg_case {
    uint16_t tool;
    uint16_t reserved[3];
    const char *arguments;
    const char *answer;
} arg_case;

static const arg_case common_cases[] = {
    {ASK_CLOSE_STATUS, {0}, "{\"bogus\":1}", "unknown argument: bogus."},
    {ASK_CLOSE_STATUS, {0}, "{\"month\":\"2026-13\"}", "month: give a month as YYYY-MM."},
    {ASK_CLOSE_STATUS, {0}, "{\"month\":202611}", "month: give a month as YYYY-MM."},
    {ASK_CLOSE_STATUS, {0}, "{\"month\":\"2027-01\"}", "month: give a month that has started."},
    {ASK_CLOSE_FISCAL, {0}, "{\"month\":\"2030-01\"}", "month: give a month that has started."},
    {ASK_CLOSE_DEVICES, {0}, "{\"month\":\"2026-12\",\"x\":1}", "unknown argument: x."},
    {ASK_CLOSE_EXPORT, {0}, "{\"part\":\"files\"}", "month: required."},
    {ASK_CLOSE_EXPORT, {0}, "{\"month\":\"2026-11\"}", "part: required."},
    {ASK_CLOSE_EXPORT, {0}, "{\"month\":\"2026-11\",\"part\":\"all\"}",
     "part: give manifest, files, bank_lines, fiscal, purchases or cash."},
    {ASK_CLOSE_EXPORT, {0}, "{\"month\":\"2026-11\",\"part\":\"files\",\"offset\":65536}",
     "offset: give a whole number from 0 to 65535."},
    {ASK_CLOSE_CLOSE, {0}, "{}", "month: required."},
    {ASK_CLOSE_REOPEN, {0}, "{\"month\":\"2026-11\"}", "reason: required."},
    {ASK_CLOSE_REOPEN, {0}, "{\"month\":\"2026-11\",\"reason\":\"a\\nb\"}",
     "reason: give 1 to 56 bytes of text without line breaks."},
    {ASK_CLOSE_REOPEN, {0},
     "{\"month\":\"2026-11\",\"reason\":\"123456789012345678901234567890123456789012345678901234567\"}",
     "reason: give 1 to 56 bytes of text without line breaks."},
    {ASK_CLOSE_PNL, {0}, "{\"view\":\"cash\"}", "view: give accounting, real or both."},
    {ASK_CLOSE_CLASS, {0}, "{\"class\":\"rent\"}", "eik: required."},
    {ASK_CLOSE_CLASS, {0}, "{\"eik\":\"121212122\",\"class\":\"rent\"}", "eik: give 9 or 13 digits of a valid EIK."},
    {ASK_CLOSE_CLASS, {0}, "{\"eik\":\"121212121\"}", "class: required."},
    {ASK_CLOSE_CLASS, {0}, "{\"eik\":\"121212121\",\"class\":\"food\"}",
     "class: give one of stock, rent, utilities, security, services, marketing, equipment, fees, other or none."},
};

static const arg_case confirm_cases[] = {
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\"}", "item: required."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"bank\"}",
     "item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, paper_invoices_scanned, "
     "undocumented_reviewed or package_sent."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"maybe\"}",
     "mark: give confirm, waive or withdraw."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"cash\"}", "mark: cash is computed; waive it instead."},
    {ASK_CLOSE_CONFIRM, {0},
     "{\"month\":\"2026-11\",\"item\":\"paper_invoices_scanned\",\"mark\":\"waive\",\"note\":\"x\"}",
     "mark: paper_invoices_scanned is confirmed by a person; it cannot be waived."},
    {ASK_CLOSE_CONFIRM, {0},
     "{\"month\":\"2026-11\",\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"nope\",\"note\":\"x\"}",
     "account: give an account label or id from books accounts."},
    {ASK_CLOSE_CONFIRM, {0},
     "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\",\"account\":\"wallet-x\",\"note\":\"x\"}",
     "account: only to waive statements."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"device\":\"bar-9\"}",
     "device: give a device label or id from devices."},
    {ASK_CLOSE_CONFIRM, {0},
     "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\",\"device\":\"bar-a\",\"note\":\"x\"}",
     "device: only to waive fiscal."},
    {ASK_CLOSE_CONFIRM, {0},
     "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"device\":\"bar-a\",\"kind\":\"z\"}",
     "kind: give payments or vat."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"kind\":\"vat\"}",
     "kind: only with device."},
    {ASK_CLOSE_CONFIRM, {0},
     "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\",\"note\":\"1234567890123456789012345678901234567890123456789\"}",
     "note: give 1 to 48 bytes of text without line breaks."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\"}", "note: required to waive."},
    {ASK_CLOSE_CONFIRM, {0}, "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"withdraw\",\"note\":\"x\"}",
     "note: not with withdraw."},
};

static const arg_case device_cases[] = {
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"Bar\"}",
     "label: give 1 to 16 lower-case letters, digits or '-', starting with a letter."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"vendor\":\"epson\"}", "vendor: give datecs, daisy or other."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"register\":\"kitchen\"}", "register: give door, bar or other."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"mirror\":\"yes\"}", "mirror: give pos or none."},
    {ASK_CLOSE_SET_DEVICE, {0},
     "{\"label\":\"bar-3\",\"vendor\":\"daisy\",\"register\":\"other\",\"mirror\":\"pos\",\"pos_register\":4,"
     "\"serial\":\"QB3\",\"from_date\":\"2026-12-01\"}",
     "mirror: pos only for register door or bar."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"pos_register\":0}",
     "pos_register: give a whole number from 1 to 65535."},
    {ASK_CLOSE_SET_DEVICE, {0},
     "{\"label\":\"bar-3\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"serial\":\"QB3\","
     "\"from_date\":\"2026-12-01\"}",
     "pos_register: required with mirror pos."},
    {ASK_CLOSE_SET_DEVICE, {0},
     "{\"label\":\"bar-3\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"none\",\"pos_register\":4,"
     "\"serial\":\"QB3\",\"from_date\":\"2026-12-01\"}",
     "pos_register: not with mirror none."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"serial\":\"QB-3\"}", "serial: give 1 to 16 letters and digits."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"fiscal_memory\":\"12345678901234567\"}",
     "fiscal_memory: give 1 to 16 letters and digits."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"label\":\"bar-3\",\"from_date\":\"1999-12-31\"}",
     "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
    {ASK_CLOSE_SET_DEVICE, {0}, "{\"device\":\"2\",\"to_date\":\"2026-02-30\"}",
     "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."},
};

static const arg_case report_cases[] = {
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"kind\":\"vat\"}", "device: required."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\"}", "kind: required."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"source\":\"tape\"}",
     "source: give printed or zsum."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"currency\":\"USD\"}",
     "currency: give EUR or BGN."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"figures\":5}",
     "figures: give an object of the report's figures."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"payments\",\"figures\":{\"group_a\":1}}",
     "figures.group_a: not part of a payments report."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"figures\":{\"cash\":1}}",
     "figures.cash: not part of a vat report."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"payments\",\"figures\":{\"cash\":1.234}}",
     "figures.cash: give an amount with at most two decimals, at most 100000000 in size."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"figures\":{\"rate_b\":\"30.00\"}}",
     "figures.rate_b: give a percent from 0.00 to 25.00 with two decimals."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"payments\",\"figures\":{},\"other_groups\":true}",
     "other_groups: only with kind vat."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"gate-b\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":-1}",
     "first_z: give a whole number from 0 to 4294967295."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"gate-b\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":9,"
     "\"last_z\":8}",
     "last_z: must not be below first_z."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"gate-b\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"z_count\":256}",
     "z_count: give a whole number from 0 to 255."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"gate-b\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":1,"
     "\"last_z\":3,\"z_count\":4}",
     "z_count: give at most last_z - first_z + 1."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"figures\":{},\"file_id\":0}",
     "file_id: give a whole number from 1 to 8192."},
    {ASK_CLOSE_REPORT, {0}, "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"figures\":{},\"file_id\":41}",
     "file_id: no file 41."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"gate-b\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"file_id\":3}",
     "file_id: not with source zsum."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"payments\",\"figures\":{},\"file_id\":3,"
     "\"review\":[\"cash\",\"group_b\"]}",
     "review: give at most 5 different figure names of a payments report."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"vat\",\"review\":[\"vat\",\"vat\"]}",
     "review: give at most 5 different figure names of a vat report."},
    {ASK_CLOSE_REPORT, {0},
     "{\"month\":\"2026-11\",\"device\":\"bar-a\",\"kind\":\"payments\",\"figures\":{},\"file_id\":3,"
     "\"checked\":\"yes\"}",
     "checked: give true or false."},
};

static void run_cases(ctest_t *test, const arg_case *cases, size_t count) {
    for (size_t place = 0; place < count; place++) {
        CHECK(test, ask_close_ask_bench_refused(cases[place].tool, cases[place].arguments, cases[place].answer));
    }
}

static void t_common_argument_errors(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    run_cases(test, common_cases, sizeof common_cases / sizeof common_cases[0]);
}

static void t_confirm_argument_errors(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    run_cases(test, confirm_cases, sizeof confirm_cases / sizeof confirm_cases[0]);
}

static void t_device_argument_errors(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    run_cases(test, device_cases, sizeof device_cases / sizeof device_cases[0]);
}

static void t_report_argument_errors(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    run_cases(test, report_cases, sizeof report_cases / sizeof report_cases[0]);
}

static void t_a_non_object_argument_is_broken_for_every_tool(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    for (uint16_t tool = ASK_CLOSE_FIRST_TOOL; tool <= ASK_CLOSE_LAST_TOOL; tool++) {
        CHECK(test, ask_close_ask_bench_broken(tool, "[1]"));
        CHECK(test, ask_close_ask_bench_broken(tool, "7"));
        CHECK(test, ask_close_ask_bench_broken(tool, "{\"month\":"));
    }
}

static void t_the_first_error_in_contract_order_wins(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"zz\":1,\"device\":\"bar-9\"}", "unknown argument: zz."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"bar-9\",\"month\":\"x\"}",
                                  "device: give a device label or id from devices."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"9\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT, "{\"device\":\"4\",\"kind\":\"vat\"}",
                                  "device: give a device label or id from devices."));
}

static void t_later_tools_keep_their_contract_order(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_EXPORT, "{\"part\":\"x\",\"offset\":-1}", "month: required."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_EXPORT, "{\"month\":\"2026-11\",\"part\":\"x\",\"offset\":-1}",
                                  "part: give manifest, files, bank_lines, fiscal, purchases or cash."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REOPEN, "{\"reason\":\"\"}", "month: required."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REOPEN, "{\"month\":\"2026-11\",\"reason\":\"\"}",
                                  "reason: give 1 to 56 bytes of text without line breaks."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_CONFIRM, "{\"month\":\"x\",\"item\":\"bank\"}",
                                  "month: give a month as YYYY-MM."));
}

static void t_an_unknown_name_is_shown_with_question_marks(ctest_t *test) {
    CHECK(test, ask_close_ask_bench_seeded());
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_CLOSE, "{\"a\\tb\":1}", "unknown argument: a?b."));
    CHECK(test, ask_close_ask_bench_refused(ASK_CLOSE_REPORT,
                                  "{\"device\":\"1\",\"kind\":\"payments\",\"figures\":{\"c\\nd\":1}}",
                                  "figures.c?d: not part of a payments report."));
}

CTEST_SUITE("ask_close_args", {"common_argument_errors", t_common_argument_errors},
            {"confirm_argument_errors", t_confirm_argument_errors},
            {"device_argument_errors", t_device_argument_errors},
            {"report_argument_errors", t_report_argument_errors},
            {"a_non_object_argument_is_broken_for_every_tool", t_a_non_object_argument_is_broken_for_every_tool},
            {"the_first_error_in_contract_order_wins", t_the_first_error_in_contract_order_wins},
            {"later_tools_keep_their_contract_order", t_later_tools_keep_their_contract_order},
            {"an_unknown_name_is_shown_with_question_marks", t_an_unknown_name_is_shown_with_question_marks})
