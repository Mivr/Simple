#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void bank_seed(void) {
    fx_card_sale(1, FX_FIRST_DAY, 2500, 200);
    fx_card_sale(2, FX_FIRST_DAY, 1500, 0);
    fx_card_taken_up_to(FX_FIRST_NIGHT + 100000);
    fx_card_rejected(3, FX_FIRST_DAY);
    fx_wallet_balance(77, 100000, 90000);
    fx_wallet_payee(1, "Payee One", "Friendly");
    fx_wallet_txn(2, 77, -1200, "rent");
    fx_wallet_txn(1, 77, 5000, "top up");
    fx_wallet_rejected(5);
    fx_payreq_added(1, 12000, "Supplier invoice");
    fx_payreq_paid(1, 2);
    fx_payreq_rejected(4);
}

static void t_an_empty_log_dumps_the_bank_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("bank."), 3);
    CHECK(test, fx_has("bank.card_counts nights=0 kept=0 taken_up_to=0 newest=0 frozen_up_to=0 rejected=0"));
    CHECK(test, fx_has("bank.wallet_counts wallets=0 payees=0 txns=0 newest_txn=0 rejected=0"));
    CHECK(test, fx_has("bank.request_counts requests=0 rejected=0 refused=0"));
}

static void t_the_bank_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("bank."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("bank."), 0);
}

static void t_card_sales_print_by_id_and_a_night_prints_its_sums(ctest_t *test) {
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("bank.card_night night=20787 sales=0 other_sales=0 not_counted=2 refused=0 amount=0 tip=0 other=0 "
                       "commission=0 not_counted_cents=4000"));
    CHECK(test, fx_has("bank.card_sale id=b7000000000000000000000000000001 inserted=1796036801 night=20787 amount=2500 "
                       "tip=200 commission=50 terminal=7001 status=1 type=1 flags=1"));
    CHECK(test, fx_has("bank.card_sale id=b7000000000000000000000000000002 inserted=1796036802 night=20787 amount=1500 tip=0 "
                       "commission=30 terminal=7001 status=1 type=1 flags=1"));
    CHECK(test, fx_ordered("bank.card_sale id=b7000000000000000000000000000001", "bank.card_sale id=b7000000000000000000000000000002"));
}

static void t_the_card_counts_hold_the_marks_and_rejections(ctest_t *test) {
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("bank.card_counts nights=1 kept=2 taken_up_to=1796100000 newest=1796036802 frozen_up_to=0 rejected=1"));
}

static void t_a_wallet_and_a_payee_print_their_stored_fields(ctest_t *test) {
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("bank.wallet wallet=77 amount=100000 available=90000 overdraft=500 changed=1796000000 currency=978 "
                       "primary=1"));
    CHECK(test, fx_has("bank.payee account=b7000000000000000000000000000001 iban=\"BG80BNBG96611020345678\" flags=0 "
                       "currency=978 name=\"Payee One\" friendly=\"Friendly\""));
}

static void t_transactions_print_by_id_not_by_arrival(ctest_t *test) {
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("bank.txn id=b7000000000000000000000000000001 created=1796000060 amount=5000 balance_after=105000 "
                       "wallet=77 subtype=12 type=2 text=\"top up\""));
    CHECK(test, fx_has("bank.txn id=b7000000000000000000000000000002 created=1796000120 amount=-1200 balance_after=98800 "
                       "wallet=77 subtype=12 type=2 text=\"rent\""));
    CHECK(test, fx_ordered("bank.txn id=b7000000000000000000000000000001", "bank.txn id=b7000000000000000000000000000002"));
    CHECK(test, fx_has("bank.wallet_counts wallets=1 payees=1 txns=2 newest_txn=1796000120 rejected=1"));
}

static void t_a_paid_request_prints_its_reason_and_the_paying_txn(ctest_t *test) {
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("bank.request id=1 requested_by=3 requested=1796000000 amount=12000 due_day=20794 paid_day=20787 "
                       "closed_by=4 closed=1796003600 status=2 paid_by=2 iban=\"BG80BNBG96611020345678\" "
                       "txn=b7000000000000000000000000000002 reason=\"Supplier invoice\""));
    CHECK(test, fx_has("bank.request_counts requests=1 rejected=1 refused=0"));
}

static void t_the_old_log_is_unchanged_after_a_bank_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    bank_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_bank",
            {"an_empty_log_dumps_the_bank_counts_at_zero", t_an_empty_log_dumps_the_bank_counts_at_zero},
            {"the_bank_family_is_left_out_unless_asked_for", t_the_bank_family_is_left_out_unless_asked_for},
            {"card_sales_print_by_id_and_a_night_prints_its_sums", t_card_sales_print_by_id_and_a_night_prints_its_sums},
            {"the_card_counts_hold_the_marks_and_rejections", t_the_card_counts_hold_the_marks_and_rejections},
            {"a_wallet_and_a_payee_print_their_stored_fields", t_a_wallet_and_a_payee_print_their_stored_fields},
            {"transactions_print_by_id_not_by_arrival", t_transactions_print_by_id_not_by_arrival},
            {"a_paid_request_prints_its_reason_and_the_paying_txn", t_a_paid_request_prints_its_reason_and_the_paying_txn},
            {"the_old_log_is_unchanged_after_a_bank_dump", t_the_old_log_is_unchanged_after_a_bank_dump})
