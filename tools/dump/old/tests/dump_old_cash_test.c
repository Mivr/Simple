#include <string.h>

#include "ctest/ctest.h"
#include "tools/dump/old/tests/dumpfx.h"

enum { IMAGE = 1 << 17 };

static unsigned char g_before[IMAGE];
static unsigned char g_after[IMAGE];

static void cash_seed(void) {
    fx_cash_entry(1, 1250, "Supplier One", "Bought ice");
    fx_cash_income(2, FX_FIRST_DAY, 400);
    fx_cash_void(1, 1, "typed twice");
    fx_cash_count(1, FX_FIRST_DAY, 6000, "end of night");
    fx_cash_rejected(FX_FIRST_DAY);
}

static void t_an_empty_log_dumps_the_cash_counts_at_zero(ctest_t *test) {
    dump_old_fx_start();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("cash."), 1);
    CHECK(test, fx_has("cash.counts entries=0 counts=0 voids=0 rejected=0 texts_refused=0"));
}

static void t_the_cash_family_is_left_out_unless_asked_for(ctest_t *test) {
    dump_old_fx_start();
    cash_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_PHASE3), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("cash."), 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_VENUE | DUMP_OLD_NOTIFY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_count("cash."), 0);
}

static void t_an_entry_prints_its_stored_fields_and_texts(ctest_t *test) {
    dump_old_fx_start();
    cash_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("cash.entry id=2 night=20787 amount=400 recorded_by=3 recorded=1796041900 import_key=0 direction=1 "
                       "kind=1 category=1 till=1 flags=0 counterparty=\"\" note=\"\""));
    CHECK_EQ_U64(test, fx_report()->events, fx_facts());
}

static void t_a_voided_entry_keeps_its_flag_and_its_void_line(ctest_t *test) {
    dump_old_fx_start();
    cash_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("cash.entry id=1 night=20787 amount=1250 recorded_by=3 recorded=1796041800 import_key=0 direction=2 "
                       "kind=2 category=2 till=0 flags=16 counterparty=\"Supplier One\" note=\"Bought ice\""));
    CHECK(test, fx_has("cash.void entry=1 voided_by=4 voided=1796090000 replaced_by=0 flags=0 reason=\"typed twice\""));
    CHECK_EQ_U64(test, fx_count("cash.void "), 1);
}

static void t_a_count_prints_its_pieces_and_its_note(ctest_t *test) {
    dump_old_fx_start();
    cash_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("cash.count id=1 night=20787 counted=6000 recorded_by=3 counted_at=1796042800 book=5850 import_key=0 "
                       "correction_entry=0 coins=250 flags=1 pieces_1=4 pieces_2=0 pieces_3=0 pieces_4=0 pieces_5=0 "
                       "pieces_6=0 pieces_7=0 pieces_8=0 pieces_9=2 note=\"end of night\""));
}

static void t_the_counts_hold_the_entries_voids_and_rejections(ctest_t *test) {
    dump_old_fx_start();
    cash_seed();
    CHECK(test, fx_seal());
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK(test, fx_has("cash.counts entries=2 counts=1 voids=1 rejected=1 texts_refused=0"));
    CHECK(test, fx_ordered("cash.entry id=1 ", "cash.entry id=2 "));
    CHECK(test, fx_ordered("cash.void ", "cash.count "));
}

static void t_the_old_log_is_unchanged_after_a_cash_dump(ctest_t *test) {
    size_t size;
    dump_old_fx_start();
    cash_seed();
    CHECK(test, fx_seal());
    size = fx_log_image(g_before, IMAGE);
    CHECK(test, size > 0);
    CHECK_EQ_I64(test, dump_old_fx_run(DUMP_OLD_MONEY), DUMP_OLD_OK);
    CHECK_EQ_U64(test, fx_report()->torn_bytes, 0);
    CHECK_EQ_U64(test, fx_log_image(g_after, IMAGE), size);
    CHECK(test, memcmp(g_before, g_after, size) == 0);
}

CTEST_SUITE("dump_old_cash",
            {"an_empty_log_dumps_the_cash_counts_at_zero", t_an_empty_log_dumps_the_cash_counts_at_zero},
            {"the_cash_family_is_left_out_unless_asked_for", t_the_cash_family_is_left_out_unless_asked_for},
            {"an_entry_prints_its_stored_fields_and_texts", t_an_entry_prints_its_stored_fields_and_texts},
            {"a_voided_entry_keeps_its_flag_and_its_void_line", t_a_voided_entry_keeps_its_flag_and_its_void_line},
            {"a_count_prints_its_pieces_and_its_note", t_a_count_prints_its_pieces_and_its_note},
            {"the_counts_hold_the_entries_voids_and_rejections", t_the_counts_hold_the_entries_voids_and_rejections},
            {"the_old_log_is_unchanged_after_a_cash_dump", t_the_old_log_is_unchanged_after_a_cash_dump})
