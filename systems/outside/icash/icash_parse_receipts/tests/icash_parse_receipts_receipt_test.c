#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

typedef struct receipt_spec {
    const char *receipt;
    const char *status;
    const char *type;
    const char *complete;
    const char *pos_complete;
    const char *create;
    const char *reg;
    const char *payments;
    const char *lines;
    const char *extra;
} receipt_spec;

static char long_text[6000];
static char lines[1024];

static const char cola[] = "{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1',"
                           "'OperationSaleItemPMUQuantity':'2.00000','OperationSaleItemPrice':'5.00000'}";
static const char tip_one[] = "{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1',"
                              "'OperationSaleItemPMUQuantity':'1.00000','OperationSaleItemPrice':'1.60000'}";

static receipt_spec base(void) {
    receipt_spec spec = {"5021", "'NORMAL'", "'Sell'", "'2025-12-05 22:00:00'", "'2025-12-05 21:59:50'",
                         "'2025-12-05 21:40:00'", "4",
                         "[{'PaymentPayTypeID':1,'PaymentSum':'10.00000'},{'PaymentPayTypeID':'3','PaymentSum':'7.60000'}]",
                         NULL, NULL};
    return spec;
}

static void field(const char *key, const char *value) {
    if (value == NULL) return;
    bench_doc_put(",'");
    bench_doc_put(key);
    bench_doc_put("':");
    bench_doc_put(value);
}

static bench_parsed fetch(const receipt_spec *spec, uint32_t wanted_id) {
    icash_arg arg = receipts_bench_arg();
    arg.item_id = wanted_id;
    bench_doc_begin();
    bench_doc_put("{'nonce':'1','status':1,'data':{'OperationCurrencyCode':'EUR'");
    field("OperationID", spec->receipt);
    field("OperationStatus", spec->status);
    field("OperationType", spec->type);
    field("OperationCompleteDate", spec->complete);
    field("OperationPosCompleteDate", spec->pos_complete);
    field("OperationCreateDate", spec->create);
    field("OperationCashRegisterID", spec->reg);
    field("OperationPayments", spec->payments);
    field("OperationSaleItems", spec->lines);
    if (spec->extra != NULL) bench_doc_put(spec->extra);
    bench_doc_put("}}");
    return receipts_bench_parse(ICASH_OP_RECEIPT, &arg, bench_doc());
}

static money_sales_receipt complete(void) {
    money_sales_receipt expected = receipts_bench_receipt(5021, BENCH_LATER,
                                                 (bench_sort){MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, MONEY_REG_BAR});
    expected.complete_utc = BENCH_LATER;
    expected.cash_cents = 1000;
    expected.card_cents = 760;
    return expected;
}

static bool put_as(const receipt_spec *spec, const money_sales_receipt *expected) {
    bench_parsed parsed = fetch(spec, 5021);
    return parsed.outcome == OUTCALL_OUTCOME_OK && parsed.done.answer == ICASH_ANSWER_DATA && parsed.commands == 1 &&
           parsed.done.put == 1 && parsed.done.skipped == 0 && parsed.done.status == expected->status &&
           receipts_bench_command_is(0, OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, expected, sizeof *expected);
}

static bool skipped(const receipt_spec *spec, uint32_t wanted_id) {
    bench_parsed parsed = fetch(spec, wanted_id);
    return parsed.outcome == OUTCALL_OUTCOME_OK && parsed.done.answer == ICASH_ANSWER_DATA && parsed.commands == 0 &&
           parsed.done.skipped == 1 && parsed.done.status == 0 && parsed.done.put == 0 && receipts_bench_count() == 0;
}

static void t_cash_and_card_come_from_the_pay_type_mapping(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    CHECK(test, put_as(&spec, &expected));
    spec.payments = "[{'PaymentPayTypeID':7,'PaymentSum':'-2.00000'},{'PaymentPayTypeID':2,'PaymentSum':3},"
                    "{'PaymentPayTypeID':null,'PaymentSum':'0.50'},{'PaymentPayTypeID':1,'PaymentSum':'1.005'}]";
    expected.cash_cents = 101;
    expected.card_cents = 200;
    expected.other_cents = 350;
    CHECK(test, put_as(&spec, &expected));
}

static void t_registers_map_and_a_null_register_is_other(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    spec.reg = "'1'";
    expected.reg = MONEY_REG_DOOR;
    CHECK(test, put_as(&spec, &expected));
    spec.reg = "null";
    expected.reg = MONEY_REG_OTHER;
    CHECK(test, put_as(&spec, &expected));
    spec.reg = "9";
    CHECK(test, put_as(&spec, &expected));
}

static void t_tips_sum_normal_tip_lines_only(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    lines[0] = 0;
    strcat(lines, "[");
    strcat(lines, cola);
    strcat(lines, ",");
    strcat(lines, tip_one);
    strcat(lines, ",{'SaleItemInventoryID':'9001','OperationSaleItemPrice':0.45,'OperationSaleItemPMUQuantity':2,"
                  "'OperationSaleItemStatus':'NORMAL'}");
    strcat(lines, ",{'OperationSaleItemStatus':'DELETED','SaleItemInventoryID':'TIP-1',"
                  "'OperationSaleItemPMUQuantity':'1','OperationSaleItemPrice':'5'}");
    strcat(lines, ",{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'tip-1',"
                  "'OperationSaleItemPMUQuantity':'1','OperationSaleItemPrice':'5'}]");
    spec.lines = lines;
    expected.tip_cents = 250;
    CHECK(test, put_as(&spec, &expected));
}

static void t_a_tip_is_rounded_exactly_and_cut_to_the_payments(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'0.33333',"
                 "'OperationSaleItemPrice':'0.15000'}]";
    expected.tip_cents = 5;
    CHECK(test, put_as(&spec, &expected));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'-1',"
                 "'OperationSaleItemPrice':'99.99'}]";
    expected.tip_cents = 1760;
    CHECK(test, put_as(&spec, &expected));
}

static void t_a_tip_quantity_or_price_over_the_bound_skips_the_receipt(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':"
                 "'10000.00001','OperationSaleItemPrice':'1'}]";
    CHECK(test, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'1',"
                 "'OperationSaleItemPrice':'-10000.00001'}]";
    CHECK(test, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'10000',"
                 "'OperationSaleItemPrice':'0.0001'}]";
    expected.tip_cents = 100;
    CHECK(test, put_as(&spec, &expected));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1','OperationSaleItemPMUQuantity':"
                 "'99999999','OperationSaleItemPrice':'x'}]";
    expected.tip_cents = 0;
    CHECK(test, put_as(&spec, &expected));
}

static void t_a_tip_line_without_quantity_or_price_skips_the_receipt(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPrice':'1.60000'}]";
    CHECK(test, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':null,"
                 "'OperationSaleItemPrice':'1.60000'}]";
    CHECK(test, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'1.00000'}]";
    CHECK(test, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1','OperationSaleItemPrice':'5.00000'}]";
    CHECK(test, put_as(&spec, &expected));
}

static void t_a_refund_is_kind_two(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    spec.type = "'ReturnClient'";
    expected.kind = MONEY_RECEIPT_REFUND;
    CHECK(test, put_as(&spec, &expected));
    spec.type = "'Revision'";
    CHECK(test, skipped(&spec, 5021));
}

static void t_open_and_temp_receipts_take_the_device_time_night(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected;
    spec.status = "'POS_OPEN'";
    spec.complete = "'0000-00-00 00:00:00'";
    spec.pos_complete = "'2025-12-05 09:30:00'";
    expected = receipts_bench_receipt(5021, 1764919800, (bench_sort){MONEY_RECEIPT_OPEN, MONEY_RECEIPT_SALE, MONEY_REG_BAR});
    expected.cash_cents = 1000;
    expected.card_cents = 760;
    CHECK(test, put_as(&spec, &expected));
    spec.status = "'TEMP'";
    spec.pos_complete = "null";
    spec.create = "'2025-12-05 11:00:00'";
    expected.night = receipts_bench_receipt(1, 1764925200, (bench_sort){0, 0, 0}).night;
    CHECK(test, put_as(&spec, &expected));
}

static void t_a_deleted_receipt_is_void_by_its_best_time(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = receipts_bench_receipt(5021, BENCH_LATER,
                                                 (bench_sort){MONEY_RECEIPT_VOID, MONEY_RECEIPT_SALE, MONEY_REG_BAR});
    spec.status = "'DELETED'";
    spec.pos_complete = "''";
    spec.payments = "[]";
    CHECK(test, put_as(&spec, &expected));
    spec.complete = "'0000-00-00 00:00:00'";
    spec.create = "'2025-12-04 23:00:00'";
    expected.night = receipts_bench_receipt(1, BENCH_LATER - 82800, (bench_sort){0, 0, 0}).night;
    CHECK(test, put_as(&spec, &expected));
    spec.create = "null";
    CHECK(test, skipped(&spec, 5021));
}

static void t_other_statuses_are_skipped(ctest_t *test) {
    static const char *const statuses[] = {"'EDITED'", "'FOR_DOWNLOAD'", "'DOWNLOADED'", "'normal'", "7"};
    receipt_spec spec = base();
    for (uint32_t index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        spec.status = statuses[index];
        CHECK(test, skipped(&spec, 5021));
    }
}

static void t_a_completed_receipt_needs_a_completion_time(ctest_t *test) {
    receipt_spec spec = base();
    spec.complete = "'0000-00-00 00:00:00'";
    CHECK(test, skipped(&spec, 5021));
    spec.complete = NULL;
    CHECK(test, skipped(&spec, 5021));
}

static void t_the_skipped_and_the_repeated_local_hour(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    spec.complete = "'2025-03-30 03:30:00'";
    expected.complete_utc = 1743298200;
    expected.night = receipts_bench_receipt(1, 1743298200, (bench_sort){0, 0, 0}).night;
    CHECK(test, put_as(&spec, &expected));
    spec.complete = "'2025-10-26 03:30:00'";
    expected.complete_utc = 1761438600;
    expected.night = receipts_bench_receipt(1, 1761438600, (bench_sort){0, 0, 0}).night;
    CHECK(test, put_as(&spec, &expected));
}

static void t_another_id_or_a_data_that_is_no_object_is_skipped(ctest_t *test) {
    receipt_spec spec = base();
    icash_arg arg = receipts_bench_arg();
    bench_parsed parsed;
    CHECK(test, skipped(&spec, 5022));
    spec.receipt = "'5021x'";
    CHECK(test, skipped(&spec, 5021));
    arg.item_id = 5021;
    parsed = receipts_bench_parse(ICASH_OP_RECEIPT, &arg, "{'status':1,'data':[]}");
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    parsed = receipts_bench_parse(ICASH_OP_RECEIPT, &arg, "{'status':1}");
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
}

static void t_bad_payments_or_repeated_fields_skip_the_receipt(ctest_t *test) {
    receipt_spec spec = base();
    spec.payments = "[{'PaymentPayTypeID':1}]";
    CHECK(test, skipped(&spec, 5021));
    spec.payments = "[7]";
    CHECK(test, skipped(&spec, 5021));
    spec.payments = "{'PaymentSum':1}";
    CHECK(test, skipped(&spec, 5021));
    spec = base();
    spec.extra = ",'OperationType':'Sell'";
    CHECK(test, skipped(&spec, 5021));
}

static void t_a_long_unknown_string_is_validated_and_ignored(ctest_t *test) {
    receipt_spec spec = base();
    money_sales_receipt expected = complete();
    memset(long_text, 0, sizeof long_text);
    strcpy(long_text, ",'OperationElectronicDataReceipt':'");
    memset(long_text + strlen(long_text), 'Q', 5000);
    strcat(long_text, "','OperationQrCode':{'nested':[1,2,{'deeper':null}]}");
    spec.extra = long_text;
    CHECK(test, put_as(&spec, &expected));
}

static const char unknown_id[] = "{'nonce':'1797089162','status':0,'error_message':'Wrong value for OperationID'}";

static bench_parsed fetched_raw(uint16_t operation, const char *body) {
    icash_arg arg = receipts_bench_arg();
    arg.item_id = 614;
    return receipts_bench_parse(operation, &arg, body);
}

static void t_an_unknown_operation_id_is_an_absent_receipt(ctest_t *test) {
    bench_parsed parsed = fetched_raw(ICASH_OP_RECEIPT, unknown_id);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(test, parsed.done.skipped, 1);
    CHECK_EQ_U64(test, parsed.done.status, 0);
    CHECK_EQ_U64(test, parsed.done.put, 0);
    CHECK_EQ_U64(test, parsed.commands, 0);
    parsed = fetched_raw(ICASH_OP_DELETED, unknown_id);
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, parsed.done.answer, ICASH_ANSWER_API_ERROR);
    parsed = fetched_raw(ICASH_OP_RECEIPT, "{'status':0,'error_message':'Wrong value for OperationIDs'}");
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_REFUSED);
    parsed = fetched_raw(ICASH_OP_RECEIPT, "{'status':0,'error_message':'Wrong value for WareHouseID'}");
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_REFUSED);
}

CTEST_SUITE("icash_parse_receipts_receipt",
            {"cash_and_card_come_from_the_pay_type_mapping", t_cash_and_card_come_from_the_pay_type_mapping},
            {"registers_map_and_a_null_register_is_other", t_registers_map_and_a_null_register_is_other},
            {"tips_sum_normal_tip_lines_only", t_tips_sum_normal_tip_lines_only},
            {"a_tip_is_rounded_exactly_and_cut_to_the_payments", t_a_tip_is_rounded_exactly_and_cut_to_the_payments},
            {"a_tip_quantity_or_price_over_the_bound_skips_the_receipt",
             t_a_tip_quantity_or_price_over_the_bound_skips_the_receipt},
            {"a_tip_line_without_quantity_or_price_skips_the_receipt",
             t_a_tip_line_without_quantity_or_price_skips_the_receipt},
            {"a_refund_is_kind_two", t_a_refund_is_kind_two},
            {"open_and_temp_receipts_take_the_device_time_night", t_open_and_temp_receipts_take_the_device_time_night},
            {"a_deleted_receipt_is_void_by_its_best_time", t_a_deleted_receipt_is_void_by_its_best_time},
            {"other_statuses_are_skipped", t_other_statuses_are_skipped},
            {"a_completed_receipt_needs_a_completion_time", t_a_completed_receipt_needs_a_completion_time},
            {"the_skipped_and_the_repeated_local_hour", t_the_skipped_and_the_repeated_local_hour},
            {"another_id_or_a_data_that_is_no_object_is_skipped", t_another_id_or_a_data_that_is_no_object_is_skipped},
            {"bad_payments_or_repeated_fields_skip_the_receipt", t_bad_payments_or_repeated_fields_skip_the_receipt},
            {"a_long_unknown_string_is_validated_and_ignored", t_a_long_unknown_string_is_validated_and_ignored},
            {"an_unknown_operation_id_is_an_absent_receipt", t_an_unknown_operation_id_is_an_absent_receipt})
