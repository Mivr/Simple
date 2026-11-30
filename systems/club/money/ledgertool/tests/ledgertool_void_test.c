#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/money/ledgertool/tests/ltfx.h"

static char g_args[1024];

static bool open_two_entries(void) {
    ledger_entry_t door = ltfx_entry("2026-12-04", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 10000);
    ledger_entry_t ice = ltfx_entry("2026-12-04", LEDGER_OUT, LEDGER_KIND_EXPENSE, LEDGER_CATEGORY_SUPPLIES, 1500);
    if (!ltfx_open(ltfx_local("2026-12-06", 18, 0))) return false;
    return ltfx_add(&door, "Door till", "door cash") == 1 && ltfx_add(&ice, "Ice Works", "ice") == 2;
}

static const char *void_call(const char *arguments, bool *is_error) {
    return ltfx_call("void_cash_entry", arguments, is_error);
}

static void t_a_voided_entry_stays_listed_and_counts_for_nothing(ctest_t *t) {
    ledger_void_t voided;
    size_t mark;
    bool is_error = true;
    CHECK(t, open_two_entries());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, void_call("{\"entry_id\":2,\"reason\":\"paid from the owner's pocket\"}", &is_error),
                 "Voided entry 2.\n"
                 "2026-12-04 entry 2: VOIDED, was out 15.00 | expense/supplies | Ice Works | balance 100.00 | by Ana "
                 "Petrova 2026-12-04 20:00 | voided by Ana Petrova 2026-12-06 18:00: paid from the owner's pocket | "
                 "note: ice\n"
                 "Book balance now: 100.00 EUR.\n"
                 "To enter it again with the right values, call add_cash_entry with replaces_entry_id 2.\n");
    CHECK(t, !is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "entry_voided");
    memcpy(&voided, ltfx_log_at(mark)->p.b, sizeof voided);
    CHECK_EQ_U64(t, voided.voided_by, LTFX_ANA);
    CHECK_EQ_I64(t, voided.voided_utc, ltfx_local("2026-12-06", 18, 0));
    CHECK_EQ_U64(t, voided.reason_len, 28);
    CHECK_EQ_U64(t, voided.flags, 0);
}

static void t_the_lists_after_a_void_mark_it_and_leave_it_out_of_sums(ctest_t *t) {
    const char *text;
    CHECK(t, open_two_entries());
    ltfx_ok("void_cash_entry", "{\"entry_id\":2,\"reason\":\"duplicate\"}");
    text = ltfx_ok("list_cash_ledger", "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-04\"}");
    CHECK(t, strstr(text, "2026-12-04 entry 2: VOIDED, was out 15.00 |") != NULL);
    CHECK_EQ_STR(t, ltfx_line(text, 3), "Book balance after 2026-12-04: 100.00.");
    text = ltfx_ok("get_cash_summary", "{\"from_date\":\"2026-12-04\",\"to_date\":\"2026-12-04\"}");
    CHECK_EQ_STR(t, ltfx_line(text, 2), "In 100.00 in 1 entry; out 0.00 in 0 entries; 1 voided entry not counted.");
    CHECK(t, strstr(text, "expense/supplies") == NULL);
}

static void t_a_cyrillic_reason_of_52_bytes_is_kept(ctest_t *t) {
    CHECK(t, open_two_entries());
    strcpy(g_args, "{\"entry_id\":1,\"reason\":\"");
    strcat(g_args, ltfx_repeat("Ш", 26));
    strcat(g_args, "\"}");
    CHECK(t, strstr(ltfx_ok("void_cash_entry", g_args), ltfx_repeat("Ш", 26)) != NULL);
    CHECK_EQ_U64(t, ledger_void_reason(ltfx_ctx()->ledger, ltfx_ctx()->texts, 1).len, 52);
}

static void t_a_second_void_names_the_first(ctest_t *t) {
    size_t mark;
    bool is_error = false;
    CHECK(t, open_two_entries());
    ltfx_set_caller(LTFX_BORIS);
    ltfx_ok("void_cash_entry", "{\"entry_id\":2,\"reason\":\"duplicate\"}");
    ltfx_set_caller(LTFX_ANA);
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, void_call("{\"entry_id\":2,\"reason\":\"again\"}", &is_error),
                 "Refused: entry 2 is already voided (by Boris Kolev 2026-12-06 18:00: duplicate); nothing changed.\n");
    CHECK(t, is_error);
    CHECK_EQ_STR(t, ltfx_log_types(mark), "rejected");
}

static bool open_counted(void) {
    return open_two_entries() && ltfx_count("2026-12-05", 9000, true, NULL) == 1;
}

static void t_voiding_before_a_count_needs_the_flag(ctest_t *t) {
    bool is_error = false;
    CHECK(t, open_counted());
    CHECK_EQ_STR(t, void_call("{\"entry_id\":2,\"reason\":\"duplicate\"}", &is_error),
                 "Refused: entry 2 lies before count 1 of 2026-12-05; voiding it changes that count's difference. "
                 "Give before_count true if that is intended. Nothing changed.\n");
    CHECK(t, is_error);
}

static void t_voiding_before_a_count_with_the_flag_shows_the_change(ctest_t *t) {
    ledger_void_t voided;
    size_t mark;
    CHECK(t, open_counted());
    mark = ltfx_log_size();
    CHECK_EQ_STR(t, ltfx_ok("void_cash_entry", "{\"entry_id\":2,\"reason\":\"duplicate\",\"before_count\":true}"),
                 "Voided entry 2.\n"
                 "2026-12-04 entry 2: VOIDED, was out 15.00 | expense/supplies | Ice Works | balance 100.00 | by Ana "
                 "Petrova 2026-12-04 20:00 | voided by Ana Petrova 2026-12-06 18:00: duplicate | note: ice\n"
                 "Count 1 of 2026-12-05: difference now -10.00 (within 10.00: till change); it was +5.00. Its "
                 "correction entry 3 (in 5.00) still stands; void it if the difference is now explained.\n"
                 "Book balance now: 105.00 EUR.\n"
                 "To enter it again with the right values, call add_cash_entry with replaces_entry_id 2.\n");
    memcpy(&voided, ltfx_log_at(mark)->p.b, sizeof voided);
    CHECK_EQ_U64(t, voided.flags, LEDGER_FLAG_BEFORE_COUNT);
}

static void t_voiding_a_correction_entry_marks_the_count(ctest_t *t) {
    CHECK(t, open_counted());
    CHECK(t, strstr(ltfx_ok("void_cash_entry", "{\"entry_id\":3,\"reason\":\"ice was paid twice\"}"),
                    "\nBook balance now: 85.00 EUR.\n") != NULL);
    CHECK(t, strstr(ltfx_ok("list_cash_counts", "{}"), "| difference booked as entry 3 (voided) |") != NULL);
    CHECK(t, strstr(ltfx_ok("get_cash_balance", "{}"), " Booked as correction entry 3, since voided.\n") != NULL);
}

static void t_a_full_list_of_voids_refuses_the_next(ctest_t *t) {
    size_t at;
    bool is_error = false;
    CHECK(t, ltfx_open(ltfx_local("2026-12-06", 18, 0)));
    for (at = 0; at <= LEDGER_VOIDS_CAP; at++) {
        ledger_entry_t entry = ltfx_entry("2026-12-05", LEDGER_IN, LEDGER_KIND_INCOME, LEDGER_CATEGORY_OPERATIONS, 100);
        CHECK(t, ltfx_add(&entry, NULL, NULL) == at + 1u);
        if (at < LEDGER_VOIDS_CAP) CHECK(t, ltfx_void((uint32_t)at + 1u, "x"));
    }
    CHECK_EQ_STR(t, void_call("{\"entry_id\":513,\"reason\":\"x\"}", &is_error),
                 "Refused: the list of voided entries is full (512); nothing changed.\n");
    CHECK(t, is_error);
}

CTEST_SUITE("ledgertool_void",
            {"a_voided_entry_stays_listed_and_counts_for_nothing",
             t_a_voided_entry_stays_listed_and_counts_for_nothing},
            {"the_lists_after_a_void_mark_it_and_leave_it_out_of_sums",
             t_the_lists_after_a_void_mark_it_and_leave_it_out_of_sums},
            {"a_cyrillic_reason_of_52_bytes_is_kept", t_a_cyrillic_reason_of_52_bytes_is_kept},
            {"a_second_void_names_the_first", t_a_second_void_names_the_first},
            {"voiding_before_a_count_needs_the_flag", t_voiding_before_a_count_needs_the_flag},
            {"voiding_before_a_count_with_the_flag_shows_the_change",
             t_voiding_before_a_count_with_the_flag_shows_the_change},
            {"voiding_a_correction_entry_marks_the_count", t_voiding_a_correction_entry_marks_the_count},
            {"a_full_list_of_voids_refuses_the_next", t_a_full_list_of_voids_refuses_the_next})
