#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/books/fiscal/tests/fifx.h"

static fiscal_slice_t g_empty;

static void t_payloads_have_the_contract_sizes(ctest_t *test) {
    CHECK_EQ_U64(test, sizeof(fiscal_device_t), 72);
    CHECK_EQ_U64(test, sizeof(fiscal_report_t), 72);
    CHECK_EQ_U64(test, sizeof(fiscal_rejected_t), 16);
    CHECK_EQ_U64(test, sizeof(fiscal_slice_t), 74320);
    CHECK_EQ_U64(test, sizeof(fiscal_expected_t), 88);
    CHECK_EQ_U64(test, sizeof(fiscal_device_check_t), 96);
    CHECK_EQ_U64(test, sizeof(fiscal_compare_t), 344);
    CHECK_EQ_U64(test, sizeof(fiscal_register_month_t), 88);
}

static void t_device_fields_sit_at_their_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, pos_register), 2);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, from_day), 4);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, to_day), 8);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, vendor), 15);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, serial), 16);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, memory), 32);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, label), 48);
    CHECK_EQ_U64(test, offsetof(fiscal_device_t, mirror), 64);
}

static void t_report_fields_sit_at_their_offsets(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, currency), 2);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, month_day), 4);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, file), 8);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, first_z), 12);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, last_z), 16);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, source), 22);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, z_count), 23);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, amounts), 24);
    CHECK_EQ_U64(test, offsetof(fiscal_report_t, rates), 64);
    CHECK_EQ_U64(test, offsetof(fiscal_rejected_t, reason), 8);
    CHECK_EQ_U64(test, offsetof(fiscal_rejected_t, source), 9);
}

static void t_the_slice_keeps_its_counters_at_the_end(ctest_t *test) {
    CHECK_EQ_U64(test, offsetof(fiscal_slice_t, reports), 576);
    CHECK_EQ_U64(test, offsetof(fiscal_slice_t, n_devices), 74304);
    CHECK_EQ_U64(test, offsetof(fiscal_slice_t, n_reports), 74308);
    CHECK_EQ_U64(test, offsetof(fiscal_slice_t, n_rejected), 74312);
    CHECK_EQ_U64(test, FISCAL_SLICE, 58);
}

static bool type_is(size_t row, uint16_t id, uint8_t class_kind, uint16_t bytes) {
    return fiscal_types[row].id == id && fiscal_types[row].cls == class_kind && fiscal_types[row].payload == bytes;
}

static void t_two_commands_and_three_facts_are_declared(ctest_t *test) {
    CHECK_EQ_U64(test, fiscal_n_types, 5);
    CHECK(test, type_is(0, 0x1020, EV_EPHEMERAL, 72));
    CHECK(test, type_is(1, 0x1021, EV_EPHEMERAL, 72));
    CHECK(test, type_is(2, 0x1060, EV_DURABLE, 72));
    CHECK(test, type_is(3, 0x1061, EV_DURABLE, 72));
    CHECK(test, type_is(4, 0x1062, EV_DURABLE, 16));
}

static void t_the_module_folds_its_slice_and_reads_monthend(ctest_t *test) {
    const club_reactor_t *reactor = &fiscal_module.reactors[0];
    CHECK_EQ_U64(test, fiscal_module.n_folds, 1);
    CHECK_EQ_U64(test, fiscal_module.folds[0].slice, FISCAL_SLICE);
    CHECK_EQ_U64(test, fiscal_module.folds[0].bytes, sizeof(fiscal_slice_t));
    CHECK_EQ_U64(test, fiscal_module.folds[0].n_in, 3);
    CHECK_EQ_U64(test, fiscal_module.n_reactors, 1);
    CHECK_EQ_U64(test, reactor->n_reads, 2);
    CHECK_EQ_U64(test, reactor->reads[0], FISCAL_SLICE);
    CHECK_EQ_U64(test, reactor->reads[1], MONTHEND_SLICE);
    CHECK_EQ_U64(test, reactor->max_emit, 1);
    CHECK_EQ_U64(test, reactor->rank, CLUB_RANK_DOMAIN);
}

static void t_an_empty_slice_holds_nothing(ctest_t *test) {
    const fiscal_device_t *found[FISCAL_DEVICES_CAP];
    int32_t november = fifx_month("2026-11");
    memset(&g_empty, 0, sizeof g_empty);
    CHECK(test, fiscal_device(&g_empty, 1) == NULL);
    CHECK_EQ_U64(test, fiscal_devices(&g_empty, found, FISCAL_DEVICES_CAP), 0);
    CHECK(test, fiscal_device_by_serial(&g_empty, core_str_from_cstr("XB000101"), november) == NULL);
    CHECK(test, !fiscal_active(&g_empty, 1, november));
    CHECK(test, fiscal_report(&g_empty, 1, FISCAL_REPORT_VAT, november, FIFX_EURO, FISCAL_SOURCE_PRINTED) == NULL);
}

static void t_null_inputs_give_nothing(ctest_t *test) {
    const fiscal_device_t *found[1];
    int32_t november = fifx_month("2026-11");
    fiscal_device_check_t check;
    CHECK(test, fiscal_device(NULL, 1) == NULL);
    CHECK_EQ_U64(test, fiscal_devices(NULL, found, 1), 0);
    CHECK_EQ_U64(test, fiscal_devices(&g_empty, NULL, 1), 0);
    CHECK(test, fiscal_device_by_serial(NULL, core_str_from_cstr("XB000101"), november) == NULL);
    CHECK(test, !fiscal_active(NULL, 1, november));
    CHECK(test, fiscal_report(NULL, 1, FISCAL_REPORT_VAT, november, FIFX_EURO, FISCAL_SOURCE_PRINTED) == NULL);
    CHECK(test, !fiscal_vat_ok(NULL));
    CHECK(test, !fiscal_expected(NULL, SALES_REG_BAR, november, NULL));
    CHECK(test, !fiscal_device_check(NULL, 1, november, &check));
    CHECK(test, !fiscal_compare(NULL, NULL, SALES_REG_BAR, november, NULL));
    CHECK(test, !fiscal_register_month(NULL, NULL, SALES_REG_BAR, november, NULL));
    fiscal_fold(NULL, NULL);
    fiscal_react(NULL, NULL, NULL);
}

CTEST_SUITE("fiscal_layout",
    {"payloads_have_the_contract_sizes", t_payloads_have_the_contract_sizes},
    {"device_fields_sit_at_their_offsets", t_device_fields_sit_at_their_offsets},
    {"report_fields_sit_at_their_offsets", t_report_fields_sit_at_their_offsets},
    {"the_slice_keeps_its_counters_at_the_end", t_the_slice_keeps_its_counters_at_the_end},
    {"two_commands_and_three_facts_are_declared", t_two_commands_and_three_facts_are_declared},
    {"the_module_folds_its_slice_and_reads_monthend", t_the_module_folds_its_slice_and_reads_monthend},
    {"an_empty_slice_holds_nothing", t_an_empty_slice_holds_nothing},
    {"null_inputs_give_nothing", t_null_inputs_give_nothing})
