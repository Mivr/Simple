#include "ctest/ctest.h"
#include "systems/club/books/closetool/tests/ctfx.h"

static const char zsum_on_bar[] =
    "{\"device\":\"bar-1\",\"month\":\"2026-11\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":1},"
    "\"first_z\":1,\"last_z\":1,\"z_count\":1}";

static const char door_october[] =
    "{\"device\":\"door-1\",\"month\":\"2026-10\",\"kind\":\"payments\",\"source\":\"zsum\",\"figures\":{\"cash\":1},"
    "\"first_z\":1,\"last_z\":1,\"z_count\":1}";

static void t_a_device_changes_only_what_may_change(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_ok("set_fiscal_device", "{\"device\":\"bar-1\",\"label\":\"bar-main\"}"), "Changed device 1.\n"
                 "Device 1 bar-main | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use 2025-06-01 to "
                 "now\n");
    CHECK_EQ_STR(test, ctfx_ok("set_fiscal_device", "{\"device\":\"bar-main\",\"label\":\"bar-main\"}"),
                 "Unchanged.\nDevice 1 bar-main | daisy | bar | pos 2 | serial XB000101 | memory 50000101 | in use "
                 "2025-06-01 to now\n");
    CHECK_EQ_STR(test, ctfx_error("set_fiscal_device", "{\"device\":\"1\",\"serial\":\"XB999\"}"),
                 "device: give label, pos_register, from_date or to_date to change.\n");
    CHECK_EQ_STR(test, ctfx_error("set_fiscal_device", "{\"device\":\"1\",\"label\":\"bar-main\",\"serial\":\"xb999\"}"),
                 "Refused: serial, fiscal memory, vendor, mirror and register cannot change; add the device again from "
                 "the first of a month. Nothing changed.\n");
    CHECK_EQ_STR(test, ctfx_error("set_fiscal_device", "{\"device\":\"1\",\"label\":\"door-1\"}"),
                 "Refused: door-1 is already used by device 2; nothing changed.\n");
    CHECK_EQ_STR(test, ctfx_error("set_fiscal_device", "{\"device\":\"door-1\",\"to_date\":\"2026-01-01\"}"),
                 "Refused: to_date is before from_date; nothing changed.\n");
    CHECK_EQ_STR(test, ctfx_ok("set_fiscal_device", "{\"device\":\"door-1\",\"to_date\":\"2026-12-31\"}"),
                 "Changed device 2.\nDevice 2 door-1 | datecs | door | not mirrored | serial XD000201 | memory "
                 "02000201 | in use 2026-02-01 to 2026-12-31\n");
}

static void t_a_new_device_needs_its_fields_and_a_free_serial(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_error("set_fiscal_device", "{\"label\":\"bar-9\"}"), "vendor: required.\n");
    CHECK_EQ_STR(test,
                 ctfx_error("set_fiscal_device", "{\"label\":\"bar-9\",\"vendor\":\"daisy\",\"register\":\"bar\","
                                                 "\"mirror\":\"none\",\"serial\":\"XD000201\",\"from_date\":"
                                                 "\"2026-12-01\"}"),
                 "Refused: serial XD000201 is device 2 on those days; set to_date on device 2 first. Nothing "
                 "changed.\n");
    ctfx_fail_submit(1);
    CHECK_EQ_STR(test,
                 ctfx_error("set_fiscal_device", "{\"label\":\"bar-9\",\"vendor\":\"daisy\",\"register\":\"bar\","
                                                 "\"mirror\":\"none\",\"serial\":\"XD9\",\"from_date\":\"2026-12-01\"}"),
                 "Not added: the change could not be recorded.\n");
    ctfx_forge_rejection(FISCAL_PUT_DEVICE, FISCAL_REJECT_FULL);
    CHECK_EQ_STR(test,
                 ctfx_error("set_fiscal_device", "{\"label\":\"bar-9\",\"vendor\":\"daisy\",\"register\":\"bar\","
                                                 "\"mirror\":\"none\",\"serial\":\"XD9\",\"from_date\":\"2026-12-01\"}"),
                 "Refused: the list of fiscal devices is full (8); nothing changed.\n");
}

static void t_reports_refuse_with_the_contract_words(ctest_t *test) {
    CHECK(test, ctfx_november());
    CHECK_EQ_STR(test, ctfx_error("submit_fiscal_report", zsum_on_bar),
                 "Refused: bar-1 is mirrored through the POS; its reports are printed, not summed. Nothing changed.\n");
    CHECK_EQ_STR(test,
                 ctfx_error("submit_fiscal_report", "{\"device\":\"door-1\",\"month\":\"2026-01\",\"kind\":\"payments\","
                                                    "\"source\":\"zsum\",\"figures\":{\"cash\":1},\"z_count\":0}"),
                 "Refused: door-1 was not in use in 2026-01; nothing changed.\n");
    CHECK_EQ_STR(test,
                 ctfx_error("submit_fiscal_report", "{\"device\":\"bar-1\",\"month\":\"2026-10\",\"kind\":\"payments\","
                                                    "\"figures\":{\"cash\":1,\"total\":1},\"file_id\":1290}"),
                 "Refused: a person already checked the payments report (printed) of bar-1 for 2026-10; give checked "
                 "true to replace it. Nothing changed.\n");
    CHECK(test, ctfx_close_month("2026-10-01", ctfx_local("2026-11-09", 12, 0)));
    CHECK_EQ_STR(test, ctfx_error("submit_fiscal_report", door_october),
                 "Refused: 2026-10 is closed; reopen it first. Nothing changed.\n");
    ctfx_forge_rejection(FISCAL_PUT_REPORT, FISCAL_REJECT_BAD_AMOUNT);
    CHECK_EQ_STR(test, ctfx_error("submit_fiscal_report", door_october),
                 "Refused: a figure is above 100000000 in size; nothing changed.\n");
    ctfx_forge_rejection(0, 0);
    ctfx_fail_submit(1);
    CHECK_EQ_STR(test, ctfx_error("submit_fiscal_report", door_october),
                 "Not recorded: the change could not be recorded.\n");
}

CTEST_SUITE("closetool_devices", {"a_device_changes_only_what_may_change", t_a_device_changes_only_what_may_change},
            {"a_new_device_needs_its_fields_and_a_free_serial", t_a_new_device_needs_its_fields_and_a_free_serial},
            {"reports_refuse_with_the_contract_words", t_reports_refuse_with_the_contract_words})
