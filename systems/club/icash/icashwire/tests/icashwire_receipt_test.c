#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { LATER = 1764964800, EVENING = 1764961200 };

typedef struct {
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
} receipt_t;

static icash_session_t g_session;
static char g_doc[ICASHFX_JSON_BYTES];
static char g_long[6000];

static const char cola[] = "{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1',"
                           "'OperationSaleItemPMUQuantity':'2.00000','OperationSaleItemPrice':'5.00000'}";
static const char tip_one[] = "{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1',"
                              "'OperationSaleItemPMUQuantity':'1.00000','OperationSaleItemPrice':'1.60000'}";

static receipt_t base(void) {
    receipt_t spec = {"5021", "'NORMAL'", "'Sell'", "'2025-12-05 22:00:00'", "'2025-12-05 21:59:50'",
                   "'2025-12-05 21:40:00'", "4",
                   "[{'PaymentPayTypeID':1,'PaymentSum':'10.00000'},{'PaymentPayTypeID':'3','PaymentSum':'7.60000'}]",
                   NULL, NULL};
    return spec;
}

static void put(const char *text) {
    strncat(g_doc, text, sizeof g_doc - strlen(g_doc) - 1u);
}

static void field(const char *key, const char *value) {
    if (value == NULL) return;
    put(",'");
    put(key);
    put("':");
    put(value);
}

static icashfx_parsed_t fetch(const receipt_t *spec, uint32_t wanted_id) {
    icash_arg_t arg = icashfx_arg();
    arg.id = wanted_id;
    g_doc[0] = 0;
    put("{'nonce':'1','status':1,'data':{'OperationCurrencyCode':'EUR'");
    field("OperationID", spec->receipt);
    field("OperationStatus", spec->status);
    field("OperationType", spec->type);
    field("OperationCompleteDate", spec->complete);
    field("OperationPosCompleteDate", spec->pos_complete);
    field("OperationCreateDate", spec->create);
    field("OperationCashRegisterID", spec->reg);
    field("OperationPayments", spec->payments);
    field("OperationSaleItems", spec->lines);
    if (spec->extra != NULL) put(spec->extra);
    put("}}");
    return icashfx_parse(&g_session, ICASH_OP_RECEIPT, &arg, g_doc);
}

static sales_receipt_t complete(void) {
    sales_receipt_t expected = icashfx_receipt(5021, LATER, SALES_STATUS_COMPLETE, SALES_KIND_SALE, SALES_REG_BAR);
    expected.complete_utc = LATER;
    expected.cash_cents = 1000;
    expected.card_cents = 760;
    return expected;
}

static bool put_as(const receipt_t *spec, const sales_receipt_t *expected) {
    icashfx_parsed_t parsed = fetch(spec, 5021);
    return parsed.outcome == CLUB_NET_OK && parsed.done.answer == ICASH_ANSWER_DATA && parsed.commands == 1 &&
           parsed.done.put == 1 && parsed.done.skipped == 0 && parsed.done.status == expected->status &&
           icashfx_command_is(0, SALES_PUT_RECEIPT, expected, sizeof *expected);
}

static bool skipped(const receipt_t *spec, uint32_t wanted_id) {
    icashfx_parsed_t parsed = fetch(spec, wanted_id);
    return parsed.outcome == CLUB_NET_OK && parsed.done.answer == ICASH_ANSWER_DATA && parsed.commands == 0 &&
           parsed.done.skipped == 1 && parsed.done.status == ICASH_FETCHED_SKIPPED && parsed.done.put == 0;
}

static void t_cash_and_card_come_from_the_pay_type_mapping(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    CHECK(t, put_as(&spec, &expected));
    spec.payments = "[{'PaymentPayTypeID':7,'PaymentSum':'-2.00000'},{'PaymentPayTypeID':2,'PaymentSum':3},"
                 "{'PaymentPayTypeID':null,'PaymentSum':'0.50'},{'PaymentPayTypeID':1,'PaymentSum':'1.005'}]";
    expected.cash_cents = 101;
    expected.card_cents = 200;
    expected.other_cents = 350;
    CHECK(t, put_as(&spec, &expected));
}

static void t_registers_map_and_a_null_register_is_other(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.reg = "'1'";
    expected.reg = SALES_REG_DOOR;
    CHECK(t, put_as(&spec, &expected));
    spec.reg = "null";
    expected.reg = SALES_REG_OTHER;
    CHECK(t, put_as(&spec, &expected));
    spec.reg = "9";
    CHECK(t, put_as(&spec, &expected));
}

static void t_tips_sum_normal_tip_lines_only(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    static char lines[1024];
    icashfx_session_open(&g_session);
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
    CHECK(t, put_as(&spec, &expected));
}

static void t_a_tip_is_rounded_exactly_and_cut_to_the_payments(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'0.33333',"
              "'OperationSaleItemPrice':'0.15000'}]";
    expected.tip_cents = 5;
    CHECK(t, put_as(&spec, &expected));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'-1',"
              "'OperationSaleItemPrice':'99.99'}]";
    expected.tip_cents = 1760;
    CHECK(t, put_as(&spec, &expected));
}

static void t_a_tip_quantity_or_price_over_the_bound_skips_the_receipt(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'10000.00001',"
              "'OperationSaleItemPrice':'1'}]";
    CHECK(t, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'1',"
              "'OperationSaleItemPrice':'-10000.00001'}]";
    CHECK(t, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'10000',"
              "'OperationSaleItemPrice':'0.0001'}]";
    expected.tip_cents = 100;
    CHECK(t, put_as(&spec, &expected));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1','OperationSaleItemPMUQuantity':'99999999',"
              "'OperationSaleItemPrice':'x'}]";
    expected.tip_cents = 0;
    CHECK(t, put_as(&spec, &expected));
}

static void t_a_tip_line_without_quantity_or_price_skips_the_receipt(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPrice':'1.60000'}]";
    CHECK(t, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':null,"
                 "'OperationSaleItemPrice':'1.60000'}]";
    CHECK(t, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'TIP-1','OperationSaleItemPMUQuantity':'1.00000'}]";
    CHECK(t, skipped(&spec, 5021));
    spec.lines = "[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1','OperationSaleItemPrice':'5.00000'}]";
    CHECK(t, put_as(&spec, &expected));
}

static void t_a_refund_is_kind_two(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.type = "'ReturnClient'";
    expected.kind = SALES_KIND_REFUND;
    CHECK(t, put_as(&spec, &expected));
    spec.type = "'Revision'";
    CHECK(t, skipped(&spec, 5021));
}

static void t_open_and_temp_receipts_take_the_device_time_night(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.status = "'POS_OPEN'";
    spec.complete = "'0000-00-00 00:00:00'";
    spec.pos_complete = "'2025-12-05 09:30:00'";
    expected = icashfx_receipt(5021, 1764919800, SALES_STATUS_OPEN, SALES_KIND_SALE, SALES_REG_BAR);
    expected.cash_cents = 1000;
    expected.card_cents = 760;
    CHECK(t, put_as(&spec, &expected));
    spec.status = "'TEMP'";
    spec.pos_complete = "null";
    spec.create = "'2025-12-05 11:00:00'";
    expected.night = icashfx_receipt(1, 1764925200, 0, 0, 0).night;
    CHECK(t, put_as(&spec, &expected));
}

static void t_a_deleted_receipt_is_void_by_its_best_time(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = icashfx_receipt(5021, LATER, SALES_STATUS_VOID, SALES_KIND_SALE, SALES_REG_BAR);
    icashfx_session_open(&g_session);
    spec.status = "'DELETED'";
    spec.pos_complete = "''";
    spec.payments = "[]";
    CHECK(t, put_as(&spec, &expected));
    spec.complete = "'0000-00-00 00:00:00'";
    spec.create = "'2025-12-04 23:00:00'";
    expected.night = icashfx_receipt(1, LATER - 82800, 0, 0, 0).night;
    CHECK(t, put_as(&spec, &expected));
    spec.create = "null";
    CHECK(t, skipped(&spec, 5021));
}

static void t_other_statuses_are_skipped(ctest_t *t) {
    static const char *const statuses[] = {"'EDITED'", "'FOR_DOWNLOAD'", "'DOWNLOADED'", "'normal'", "7"};
    receipt_t spec = base();
    size_t index;
    icashfx_session_open(&g_session);
    for (index = 0; index < sizeof statuses / sizeof statuses[0]; index++) {
        spec.status = statuses[index];
        CHECK(t, skipped(&spec, 5021));
    }
}

static void t_a_completed_receipt_needs_a_completion_time(ctest_t *t) {
    receipt_t spec = base();
    icashfx_session_open(&g_session);
    spec.complete = "'0000-00-00 00:00:00'";
    CHECK(t, skipped(&spec, 5021));
    spec.complete = NULL;
    CHECK(t, skipped(&spec, 5021));
}

static void t_the_skipped_and_the_repeated_local_hour(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    spec.complete = "'2025-03-30 03:30:00'";
    expected.complete_utc = 1743298200;
    expected.night = icashfx_receipt(1, 1743298200, 0, 0, 0).night;
    CHECK(t, put_as(&spec, &expected));
    spec.complete = "'2025-10-26 03:30:00'";
    expected.complete_utc = 1761438600;
    expected.night = icashfx_receipt(1, 1761438600, 0, 0, 0).night;
    CHECK(t, put_as(&spec, &expected));
}

static void t_another_id_or_a_data_that_is_no_object_is_skipped(ctest_t *t) {
    receipt_t spec = base();
    icash_arg_t arg = icashfx_arg();
    icashfx_parsed_t parsed;
    icashfx_session_open(&g_session);
    CHECK(t, skipped(&spec, 5022));
    spec.receipt = "'5021x'";
    CHECK(t, skipped(&spec, 5021));
    arg.id = 5021;
    parsed = icashfx_parse(&g_session, ICASH_OP_RECEIPT, &arg, "{'status':1,'data':[]}");
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
    CHECK_EQ_U64(t, parsed.outcome, CLUB_NET_OK);
    parsed = icashfx_parse(&g_session, ICASH_OP_RECEIPT, &arg, "{'status':1}");
    CHECK_EQ_U64(t, parsed.done.answer, ICASH_ANSWER_DATA);
    CHECK_EQ_U64(t, parsed.done.skipped, 1);
}

static void t_bad_payments_or_repeated_fields_skip_the_receipt(ctest_t *t) {
    receipt_t spec = base();
    icashfx_session_open(&g_session);
    spec.payments = "[{'PaymentPayTypeID':1}]";
    CHECK(t, skipped(&spec, 5021));
    spec.payments = "[7]";
    CHECK(t, skipped(&spec, 5021));
    spec.payments = "{'PaymentSum':1}";
    CHECK(t, skipped(&spec, 5021));
    spec = base();
    spec.extra = ",'OperationType':'Sell'";
    CHECK(t, skipped(&spec, 5021));
}

static void t_a_long_unknown_string_is_validated_and_ignored(ctest_t *t) {
    receipt_t spec = base();
    sales_receipt_t expected = complete();
    icashfx_session_open(&g_session);
    memset(g_long, 0, sizeof g_long);
    strcpy(g_long, ",'OperationElectronicDataReceipt':'");
    memset(g_long + strlen(g_long), 'Q', 5000);
    strcat(g_long, "','OperationQrCode':{'nested':[1,2,{'deeper':null}]}");
    spec.extra = g_long;
    CHECK(t, put_as(&spec, &expected));
}

CTEST_SUITE("icashwire_receipt",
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
            {"a_long_unknown_string_is_validated_and_ignored", t_a_long_unknown_string_is_validated_and_ignored})
