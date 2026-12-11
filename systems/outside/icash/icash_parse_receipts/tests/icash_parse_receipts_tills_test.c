#include <string.h>

#include "ctest/ctest.h"
#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

static const char receipt_doc[] =
    "{'nonce':'1','status':1,'data':{'OperationCurrencyCode':'EUR','OperationID':5021,'OperationStatus':'NORMAL',"
    "'OperationType':'Sell','OperationCompleteDate':'2025-12-05 22:00:00','OperationPosCompleteDate':"
    "'2025-12-05 21:59:50','OperationCreateDate':'2025-12-05 21:40:00','OperationCashRegisterID':4,"
    "'OperationPayments':[{'PaymentPayTypeID':1,'PaymentSum':'10.00000'},{'PaymentPayTypeID':'3','PaymentSum':'7.60000'}],"
    "'OperationSaleItems':[{'OperationSaleItemStatus':'NORMAL','SaleItemInventoryID':'COLA-1',"
    "'OperationSaleItemPMUQuantity':'1.00000','OperationSaleItemPrice':'2.50000'}]}}";

static icash_tills_set swapped(void) {
    icash_tills_set tills;
    memset(&tills, 0, sizeof tills);
    tills.door[0] = 4;
    tills.door_count = 1;
    tills.bar[0] = 1;
    tills.bar_count = 1;
    tills.cash[0] = 3;
    tills.cash_count = 1;
    tills.card[0] = 1;
    tills.card[1] = 4294967295u;
    tills.card_count = 2;
    memcpy(tills.tip, "COLA-1", 6);
    tills.tip_bytes[0] = 6;
    tills.tip_count = 1;
    return tills;
}

static const icash_parse_receipts_tills *tills_now(void) {
    return evtest_state(&receipts_bench_kit()->bench, "icash.tills", NULL);
}

static bench_parsed fetch_after(const icash_tills_set *tills) {
    bench_parsed failed;
    icash_arg arg = receipts_bench_arg();
    evtest_event event = {.kind = ICASH_TILLS_SET, .len = sizeof *tills, .payload = tills, .stored = true};
    uint64_t go_seq;
    memset(&failed, 0, sizeof failed);
    arg.item_id = 5021;
    if (!receipts_bench_reset() || evtest_kit_fold(receipts_bench_kit(), &event) != EVTEST_OK) return failed;
    go_seq = receipts_bench_go(ICASH_OP_RECEIPT, &arg);
    if (go_seq == 0) return failed;
    outcall_answered answered = receipts_bench_answered(go_seq);
    if (receipts_bench_answer_inline(&answered, receipt_doc) != EVTEST_OK) return failed;
    return receipts_bench_walk();
}

static void t_a_tills_set_becomes_the_tills_selector(ctest_t *test) {
    icash_tills_set tills = swapped();
    evtest_event event = {.kind = ICASH_TILLS_SET, .len = sizeof tills, .payload = &tills, .stored = true};
    CHECK(test, receipts_bench_reset());
    CHECK_EQ_I64(test, evtest_kit_fold(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK(test, tills_now() != NULL);
    if (tills_now() == NULL) return;
    CHECK_EQ_U64(test, tills_now()->door[0], 4);
    CHECK_EQ_U64(test, tills_now()->door[1], 0);
    CHECK_EQ_U64(test, tills_now()->card[1], 4294967295u);
    CHECK_EQ_U64(test, tills_now()->card_count, 2);
    CHECK_EQ_U64(test, tills_now()->tip_bytes[0], 6);
    CHECK(test, memcmp(tills_now()->tip[0], "COLA-1", 6) == 0);
    CHECK_EQ_U64(test, tills_now()->tip_count, 1);
    CHECK(test, memcmp(tills_now(), &tills, sizeof tills) == 0);
}

static void t_the_folded_tills_decide_register_pay_types_and_tips(ctest_t *test) {
    icash_tills_set tills = swapped();
    money_sales_receipt expected = receipts_bench_receipt(5021, BENCH_LATER,
                                                 (bench_sort){MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, MONEY_REG_DOOR});
    bench_parsed parsed = fetch_after(&tills);
    expected.complete_utc = BENCH_LATER;
    expected.cash_cents = 760;
    expected.card_cents = 1000;
    expected.tip_cents = 250;
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK_EQ_U64(test, parsed.commands, 1);
    CHECK(test, receipts_bench_command_is(0, OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &expected, sizeof expected));
}

static void t_unconfigured_tills_classify_nothing(ctest_t *test) {
    icash_tills_set tills;
    money_sales_receipt expected = receipts_bench_receipt(5021, BENCH_LATER,
                                                 (bench_sort){MONEY_RECEIPT_COMPLETE, MONEY_RECEIPT_SALE, MONEY_REG_OTHER});
    bench_parsed parsed;
    memset(&tills, 0, sizeof tills);
    parsed = fetch_after(&tills);
    expected.complete_utc = BENCH_LATER;
    expected.other_cents = 1760;
    CHECK_EQ_U64(test, parsed.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, receipts_bench_command_is(0, OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT, &expected, sizeof expected));
}

static void t_a_refold_of_the_log_gives_the_same_tills(ctest_t *test) {
    icash_tills_set tills = swapped();
    static icash_parse_receipts_tills folded;
    static icash_parse_receipts_tills expected;
    evtest_event event = {.kind = ICASH_TILLS_SET, .len = sizeof tills, .payload = &tills, .stored = true};
    tills.door_count = 255;
    tills.tip_bytes[3] = 255;
    CHECK(test, receipts_bench_reset());
    CHECK_EQ_I64(test, evtest_kit_fold(receipts_bench_kit(), &event), EVTEST_OK);
    CHECK(test, tills_now() != NULL);
    if (tills_now() == NULL) return;
    folded = *tills_now();
    CHECK_EQ_U64(test, folded.door_count, 255);
    CHECK_EQ_I64(test, evtest_kit_refold(receipts_bench_kit()), EVTEST_OK);
    CHECK(test, memcmp(tills_now(), &folded, sizeof folded) == 0);
    icash_parse_receipts_tills_from(&tills, &expected);
    CHECK(test, memcmp(&expected, &folded, sizeof folded) == 0);
}

CTEST_SUITE("icash_parse_receipts_tills",
            {"a_tills_set_becomes_the_tills_selector", t_a_tills_set_becomes_the_tills_selector},
            {"the_folded_tills_decide_register_pay_types_and_tips", t_the_folded_tills_decide_register_pay_types_and_tips},
            {"unconfigured_tills_classify_nothing", t_unconfigured_tills_classify_nothing},
            {"a_refold_of_the_log_gives_the_same_tills", t_a_refold_of_the_log_gives_the_same_tills})
