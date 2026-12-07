#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void books_seed(void) {
    fx_book_account(1, "main");
    fx_book_statement(1, 1, 100000, 130000);
    fx_book_line(1, 20000, "Payer One", "Ref one");
    fx_book_line(2, 10000, "Payer Two", "Ref two");
    fx_book_rejected(3);
    fx_recon_next_note("match note");
    fx_recon_member(1, 1, 1, 20000);
    fx_recon_member(1, 5, 1, -20000);
    fx_recon_reason(1, 1, 0);
    fx_recon_member(2, 1, 2, 10000);
    fx_recon_dissolve(2, "wrong");
    fx_recon_rejected(9);
    fx_fiscal_device(1, "SN0001");
    fx_fiscal_report(1, 1, 50000, 70000);
    fx_fiscal_report(1, 2, 0, 0);
    fx_fiscal_rejected(FX_FIRST_MONTH);
}

static void t_an_empty_log_dumps_the_books_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("books."), 3);
    CHECK(test, fx_has("books.bank_counts accounts=0 statements=0 lines=0 rejected=0 refused=0"));
    CHECK(test, fx_has("books.recon_counts matches=0 members=0 rejected=0 refused=0 months=0"));
    CHECK(test, fx_has("books.fiscal_counts devices=0 reports=0 rejected=0"));
}

static void t_the_books_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("books."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("books."), 0);
}

static void t_an_account_and_a_statement_print_their_stored_fields(ctest_t *test) {
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("books.account id=1 kind=1 currency=978 opened_day=20487 closed_day=0 iban=\"BG80BNBG96611020345678\" "
                       "label=\"main\""));
    CHECK(test, fx_has("books.statement id=1 account=1 source=1 from_day=20757 to_day=20786 file=5 opening=100000 "
                       "closing=130000 lines=2 source_file=0 checksum=41414141414141414141414141414141 void_reason=0"));
    CHECK(test, fx_has("books.bank_counts accounts=1 statements=1 lines=2 rejected=1 refused=0"));
}

static void t_lines_print_with_their_reference_and_names(ctest_t *test) {
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("books.line id=1 statement=1 account=1 kind=3 booked_day=20767 value_day=20768 amount=20000 "
                       "balance=120000 bank_ref=51515151515151515151515151515151 rows=1 flags=0 seq=1 subtype=3 "
                       "void_reason=0 name=\"Payer One\" reference=\"Ref one\" party_account=\"\""));
    CHECK(test, fx_has("books.line id=2 statement=1 account=1 kind=3 booked_day=20767 value_day=20768 amount=10000 "
                       "balance=110000 bank_ref=52525252525252525252525252525252 rows=1 flags=0 seq=2 subtype=3 "
                       "void_reason=0 name=\"Payer Two\" reference=\"Ref two\" party_account=\"\""));
}

static void t_a_match_prints_its_members_in_the_order_they_joined(ctest_t *test) {
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("books.match id=1 month=20758 members=3 flags=2 sum=0 opened_by=3 dissolved_by=0 note=\"match note\" "
                       "dissolve_note=\"\""));
    CHECK(test, fx_has("books.member match=1 index=0 kind=1 reason=0 undocumented=0 ref=1 night=20777 payee=0 decided_by=3 "
                       "amount=20000 flags=0"));
    CHECK(test, fx_has("books.member match=1 index=1 kind=5 reason=0 undocumented=0 ref=1 night=20777 payee=0 decided_by=3 "
                       "amount=-20000 flags=0"));
    CHECK(test, fx_has("books.member match=1 index=2 kind=5 reason=1 undocumented=0 ref=0 night=20777 payee=0 decided_by=3 "
                       "amount=0 flags=0"));
}

static void t_a_dissolved_match_keeps_its_flag_and_its_reason(ctest_t *test) {
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("books.match id=2 month=20758 members=1 flags=1 sum=10000 opened_by=3 dissolved_by=4 note=\"\" "
                       "dissolve_note=\"wrong\""));
    CHECK(test, fx_has("books.month month=20758 unbalanced=0"));
    CHECK(test, fx_has("books.recon_counts matches=2 members=4 rejected=1 refused=0 months=1"));
}

static void t_a_device_and_its_reports_print_in_the_stored_order(ctest_t *test) {
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("books.device id=1 register_kind=2 pos_register=2 from_day=20387 to_day=0 vendor=1 mirror=1 "
                       "serial=\"SN0001\" memory=\"\" label=\"bar\""));
    CHECK(test, fx_has("books.report month=20727 device=1 kind=1 currency=978 source=1 file=0 first_z=10 last_z=40 flags=0 "
                       "review=0 z_count=31 amount_1=50000 amount_2=70000 amount_3=0 amount_4=120000 amount_5=0 rate_1=0 "
                       "rate_2=0 rate_3=0 rate_4=0"));
    CHECK(test, fx_has("books.report month=20727 device=1 kind=2 currency=978 source=1 file=0 first_z=10 last_z=40 flags=0 "
                       "review=0 z_count=31 amount_1=0 amount_2=0 amount_3=0 amount_4=0 amount_5=0 rate_1=0 rate_2=2000 "
                       "rate_3=0 rate_4=0"));
    CHECK(test, fx_has("books.fiscal_counts devices=1 reports=2 rejected=1"));
}

static void t_the_old_log_is_unchanged_after_a_books_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    books_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_books",
            {"an_empty_log_dumps_the_books_counts_at_zero", t_an_empty_log_dumps_the_books_counts_at_zero},
            {"the_books_family_is_left_out_unless_asked_for", t_the_books_family_is_left_out_unless_asked_for},
            {"an_account_and_a_statement_print_their_stored_fields", t_an_account_and_a_statement_print_their_stored_fields},
            {"lines_print_with_their_reference_and_names", t_lines_print_with_their_reference_and_names},
            {"a_match_prints_its_members_in_the_order_they_joined", t_a_match_prints_its_members_in_the_order_they_joined},
            {"a_dissolved_match_keeps_its_flag_and_its_reason", t_a_dissolved_match_keeps_its_flag_and_its_reason},
            {"a_device_and_its_reports_print_in_the_stored_order", t_a_device_and_its_reports_print_in_the_stored_order},
            {"the_old_log_is_unchanged_after_a_books_dump", t_the_old_log_is_unchanged_after_a_books_dump})
