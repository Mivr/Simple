#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

typedef struct {
    const char *tool;
    const char *arguments;
    const char *answer;
} case_t;

static const case_t k_common[] = {
    {"get_month_status", "[1]", "arguments: give a JSON object.\n"},
    {"get_month_status", "{\"bogus\":1}", "unknown argument: bogus.\n"},
    {"get_month_status", "{\"month\":\"2026-13\"}", "month: give a month as YYYY-MM.\n"},
    {"get_month_status", "{\"month\":202611}", "month: give a month as YYYY-MM.\n"},
    {"get_month_status", "{\"month\":\"2027-01\"}", "month: give a month that has started.\n"},
    {"list_fiscal_devices", "{\"month\":\"2026-12\"}", NULL},
    {"get_fiscal_month", "{\"month\":\"2030-01\"}", "month: give a month that has started.\n"},
    {"export_month", "{\"part\":\"files\"}", "month: required.\n"},
    {"export_month", "{\"month\":\"2026-11\"}", "part: required.\n"},
    {"export_month", "{\"month\":\"2026-11\",\"part\":\"all\"}",
     "part: give manifest, files, bank_lines, fiscal, purchases or cash.\n"},
    {"export_month", "{\"month\":\"2026-11\",\"part\":\"files\",\"offset\":65536}",
     "offset: give a whole number from 0 to 65535.\n"},
    {"close_month", "{}", "month: required.\n"},
    {"reopen_month", "{\"month\":\"2026-11\"}", "reason: required.\n"},
    {"reopen_month", "{\"month\":\"2026-11\",\"reason\":\"a\\nb\"}",
     "reason: give 1 to 56 bytes of text without line breaks.\n"},
    {"reopen_month", "{\"month\":\"2026-11\",\"reason\":\"123456789012345678901234567890123456789012345678901234567\"}",
     "reason: give 1 to 56 bytes of text without line breaks.\n"},
    {"get_month_pnl", "{\"view\":\"cash\"}", "view: give accounting, real or both.\n"},
    {"set_supplier_class", "{\"class\":\"rent\"}", "eik: required.\n"},
    {"set_supplier_class", "{\"eik\":\"204000011\",\"class\":\"rent\"}", "eik: give 9 or 13 digits of a valid EIK.\n"},
    {"set_supplier_class", "{\"eik\":\"204000010\"}", "class: required.\n"},
    {"set_supplier_class", "{\"eik\":\"204000010\",\"class\":\"food\"}",
     "class: give one of stock, rent, utilities, security, services, marketing, equipment, fees, other or none.\n"},
};

static const case_t k_confirm[] = {
    {"confirm_month_item", "{\"month\":\"2026-11\"}", "item: required.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"bank\"}",
     "item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, paper_invoices_scanned, "
     "undocumented_reviewed or package_sent.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"maybe\"}",
     "mark: give confirm, waive or withdraw.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"cash\"}", "mark: cash is computed; waive it instead.\n"},
    {"confirm_month_item",
     "{\"month\":\"2026-11\",\"item\":\"paper_invoices_scanned\",\"mark\":\"waive\",\"note\":\"x\"}",
     "mark: paper_invoices_scanned is confirmed by a person; it cannot be waived.\n"},
    {"confirm_month_item",
     "{\"month\":\"2026-11\",\"item\":\"statements\",\"mark\":\"waive\",\"account\":\"nope\",\"note\":\"x\"}",
     "account: give an account label or id from books accounts.\n"},
    {"confirm_month_item",
     "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\",\"account\":\"wallet-eur\",\"note\":\"x\"}",
     "account: only to waive statements.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"device\":\"bar-9\"}",
     "device: give a device label or id from devices.\n"},
    {"confirm_month_item",
     "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\",\"device\":\"bar-1\",\"note\":\"x\"}",
     "device: only to waive fiscal.\n"},
    {"confirm_month_item",
     "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"device\":\"bar-1\",\"kind\":\"z\"}",
     "kind: give payments or vat.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"fiscal\",\"mark\":\"waive\",\"kind\":\"vat\"}",
     "kind: only with device.\n"},
    {"confirm_month_item",
     "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\",\"note\":\"1234567890123456789012345678901234567890123456789\"}",
     "note: give 1 to 48 bytes of text without line breaks.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"waive\"}", "note: required to waive.\n"},
    {"confirm_month_item", "{\"month\":\"2026-11\",\"item\":\"cash\",\"mark\":\"withdraw\",\"note\":\"x\"}",
     "note: not with withdraw.\n"},
};

static const case_t k_device[] = {
    {"set_fiscal_device", "{\"label\":\"Bar\"}", "label: give 1 to 16 lower-case letters, digits or '-', starting with a letter.\n"},
    {"set_fiscal_device", "{\"label\":\"bar-3\",\"vendor\":\"epson\"}", "vendor: give datecs, daisy or other.\n"},
    {"set_fiscal_device", "{\"label\":\"bar-3\",\"register\":\"kitchen\"}", "register: give door, bar or other.\n"},
    {"set_fiscal_device", "{\"label\":\"bar-3\",\"mirror\":\"yes\"}", "mirror: give pos or none.\n"},
    {"set_fiscal_device",
     "{\"label\":\"bar-3\",\"vendor\":\"daisy\",\"register\":\"other\",\"mirror\":\"pos\",\"pos_register\":4,"
     "\"serial\":\"XB3\",\"from_date\":\"2026-12-01\"}",
     "mirror: pos only for register door or bar.\n"},
    {"set_fiscal_device", "{\"label\":\"bar-3\",\"pos_register\":0}", "pos_register: give a whole number from 1 to 65535.\n"},
    {"set_fiscal_device",
     "{\"label\":\"bar-3\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"pos\",\"serial\":\"XB3\","
     "\"from_date\":\"2026-12-01\"}",
     "pos_register: required with mirror pos.\n"},
    {"set_fiscal_device",
     "{\"label\":\"bar-3\",\"vendor\":\"daisy\",\"register\":\"bar\",\"mirror\":\"none\",\"pos_register\":4,"
     "\"serial\":\"XB3\",\"from_date\":\"2026-12-01\"}",
     "pos_register: not with mirror none.\n"},
    {"set_fiscal_device", "{\"label\":\"bar-3\",\"serial\":\"XB-3\"}", "serial: give 1 to 16 letters and digits.\n"},
    {"set_fiscal_device", "{\"label\":\"bar-3\",\"fiscal_memory\":\"12345678901234567\"}",
     "fiscal_memory: give 1 to 16 letters and digits.\n"},
};

static const case_t k_report[] = {
    {"submit_fiscal_report", "{\"month\":\"2026-11\",\"kind\":\"vat\"}", "device: required.\n"},
    {"submit_fiscal_report", "{\"month\":\"2026-11\",\"device\":\"bar-1\"}", "kind: required.\n"},
    {"submit_fiscal_report", "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"source\":\"tape\"}",
     "source: give printed or zsum.\n"},
    {"submit_fiscal_report", "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"currency\":\"USD\"}",
     "currency: give EUR or BGN.\n"},
    {"submit_fiscal_report", "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"figures\":5}",
     "figures: give an object of the report's figures.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"payments\",\"figures\":{\"group_a\":1}}",
     "figures.group_a: not part of a payments report.\n"},
    {"submit_fiscal_report", "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"figures\":{\"cash\":1}}",
     "figures.cash: not part of a vat report.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"payments\",\"figures\":{\"cash\":1.234}}",
     "figures.cash: give an amount with at most two decimals, at most 100000000 in size.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"figures\":{\"rate_b\":\"30.00\"}}",
     "figures.rate_b: give a percent from 0.00 to 25.00 with two decimals.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"payments\",\"figures\":{},\"other_groups\":true}",
     "other_groups: only with kind vat.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"door-1\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":-1}",
     "first_z: give a whole number from 0 to 4294967295.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"door-1\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":9,"
     "\"last_z\":8}",
     "last_z: must not be below first_z.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"door-1\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"z_count\":256}",
     "z_count: give a whole number from 0 to 255.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"door-1\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"first_z\":1,"
     "\"last_z\":3,\"z_count\":4}",
     "z_count: give at most last_z - first_z + 1.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"figures\":{},\"file_id\":0}",
     "file_id: give a whole number from 1 to 8192.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"vat\",\"figures\":{},\"file_id\":5000}",
     "file_id: no file 5000.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"door-1\",\"kind\":\"vat\",\"source\":\"zsum\",\"figures\":{},\"file_id\":3}",
     "file_id: not with source zsum.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"payments\",\"figures\":{},\"file_id\":3,"
     "\"review\":[\"cash\",\"group_b\"]}",
     "review: give at most 5 different figure names of a payments report.\n"},
    {"submit_fiscal_report",
     "{\"month\":\"2026-11\",\"device\":\"bar-1\",\"kind\":\"payments\",\"figures\":{},\"file_id\":3,"
     "\"checked\":\"yes\"}",
     "checked: give true or false.\n"},
};

static void run_cases(ctest_t *test, const case_t *cases, size_t count) {
    size_t position;
    uint32_t before = ctfx_submits();
    for (position = 0; position < count; position++) {
        bool is_error = false;
        const char *answer = ctfx_call(cases[position].tool, cases[position].arguments, &is_error);
        if (cases[position].answer == NULL) {
            CHECK(test, !is_error);
            continue;
        }
        CHECK_EQ_STR(test, answer, cases[position].answer);
        CHECK(test, is_error);
    }
    CHECK_EQ_U64(test, ctfx_submits(), before);
}

static void t_common_argument_errors(ctest_t *test) {
    CHECK(test, ctfx_november());
    run_cases(test, k_common, sizeof k_common / sizeof k_common[0]);
}

static void t_confirm_argument_errors(ctest_t *test) {
    CHECK(test, ctfx_november());
    run_cases(test, k_confirm, sizeof k_confirm / sizeof k_confirm[0]);
}

static void t_device_argument_errors(ctest_t *test) {
    CHECK(test, ctfx_november());
    run_cases(test, k_device, sizeof k_device / sizeof k_device[0]);
}

static void t_report_argument_errors(ctest_t *test) {
    CHECK(test, ctfx_november());
    run_cases(test, k_report, sizeof k_report / sizeof k_report[0]);
}

CTEST_SUITE("closetool_args", {"common_argument_errors", t_common_argument_errors},
            {"confirm_argument_errors", t_confirm_argument_errors},
            {"device_argument_errors", t_device_argument_errors},
            {"report_argument_errors", t_report_argument_errors})
