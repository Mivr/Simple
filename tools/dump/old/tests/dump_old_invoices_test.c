#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void invoices_seed(void) {
    fx_invoice_file(1, "/inbox/a.pdf");
    fx_invoice_reading(1, "Supplier One", "INV-1");
    fx_invoice_file(2, "/inbox/b.pdf");
    fx_invoice_mark(2, "not an invoice");
    fx_invoice_payment(1, 1);
    fx_invoice_rejected(7);
}

static void t_an_empty_log_dumps_the_invoices_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("invoices."), 1);
    CHECK(test, fx_has("invoices.counts records=0 ibans=0 rejected=0 texts_refused=0"));
}

static void t_the_invoices_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    invoices_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("invoices."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("invoices."), 0);
}

static void t_a_read_invoice_prints_its_figures_codes_and_texts(ctest_t *test) {
    dump_old_fx_start();
    invoices_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("invoices.record id=1 seen=1796000000 modified=1795999400 decided=0 issued_day=20784 tax_day=20784 "
                       "due_day=20798 size=4097 net=10000 vat=2000 gross=12000 paid_ref=1 decided_by=0 corrected=0 "
                       "currency=978 pending=16 mime=1 reader_state=2 verdict=0 kind=1 method=1 flags=0 paid_by=1 review=0 "
                       "checksum=31313131313131313131313131313131 confidence=5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a5a "
                       "eik=\"100000001\" bic=\"\" iban=\"BG80BNBG96611020345678\" supplier=\"Supplier One\" vat_no=\"\" "
                       "number=\"INV-1\" path=\"/inbox/a.pdf\" drive_id=\"\" reader_note=\"\" person_note=\"\""));
    CHECK_EQ_U64(test, fx_report()->events, fx_facts());
}

static void t_a_marked_file_prints_the_verdict_and_the_person_note(ctest_t *test) {
    dump_old_fx_start();
    invoices_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("invoices.record "), 2);
    CHECK(test, fx_has("invoices.record id=2 seen=1796000000 modified=1795999400 decided=1796000100 issued_day=0 tax_day=0 "
                       "due_day=0 size=4098 net=0 vat=0 gross=0 paid_ref=0 decided_by=3 corrected=0 currency=0 pending=0 "
                       "mime=1 reader_state=1 verdict=2 kind=0 method=0 flags=0 paid_by=0 review=0 "
                       "checksum=32323232323232323232323232323232 confidence=00000000000000000000000000000000 eik=\"\" "
                       "bic=\"\" iban=\"\" supplier=\"\" vat_no=\"\" number=\"\" path=\"/inbox/b.pdf\" drive_id=\"\" "
                       "reader_note=\"\" person_note=\"not an invoice\""));
    CHECK(test, fx_ordered("invoices.record id=1 ", "invoices.record id=2 "));
}

static void t_the_invoice_counts_hold_the_ibans_and_rejections(ctest_t *test) {
    dump_old_fx_start();
    invoices_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("invoices.counts records=2 ibans=1 rejected=1 texts_refused=0"));
}

static void t_the_old_log_is_unchanged_after_a_invoices_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    invoices_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_invoices",
            {"an_empty_log_dumps_the_invoices_counts_at_zero", t_an_empty_log_dumps_the_invoices_counts_at_zero},
            {"the_invoices_family_is_left_out_unless_asked_for", t_the_invoices_family_is_left_out_unless_asked_for},
            {"a_read_invoice_prints_its_figures_codes_and_texts", t_a_read_invoice_prints_its_figures_codes_and_texts},
            {"a_marked_file_prints_the_verdict_and_the_person_note", t_a_marked_file_prints_the_verdict_and_the_person_note},
            {"the_invoice_counts_hold_the_ibans_and_rejections", t_the_invoice_counts_hold_the_ibans_and_rejections},
            {"the_old_log_is_unchanged_after_a_invoices_dump", t_the_old_log_is_unchanged_after_a_invoices_dump})
