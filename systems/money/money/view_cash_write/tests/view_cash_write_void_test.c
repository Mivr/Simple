#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/view_cash_write/tests/view_cash_write_bench.h"

enum { VOID = MONEY_TOOL_VOID_CASH_ENTRY, INCOME_IN = LEDGER_SHARED_IN, OUTGOING = LEDGER_SHARED_OUT };

static bool open_two_entries(void) {
    cwb_entry door = cwb_plain("2026-12-04", INCOME_IN, 10000);
    cwb_entry ice = cwb_plain("2026-12-04", OUTGOING, 1500);
    door.counterparty = "Door till";
    door.note = "door cash";
    ice.category = LEDGER_SHARED_CATEGORY_SUPPLIES;
    ice.counterparty = "Ice Works";
    ice.note = "ice";
    return cwb_open() && cwb_stage_entry(&door) == 1u && cwb_stage_entry(&ice) == 2u;
}

static bool open_counted(void) {
    return open_two_entries() && cwb_stage_count("2026-12-05", 9000, true) == 1u && cwb_publish();
}

static void t_a_voided_entry_stays_listed_and_counts_for_nothing(ctest_t *test) {
    bool is_error = true;
    CHECK(test, open_two_entries() && cwb_publish());
    CHECK_EQ_STR(test, cwb_call(VOID, "{\"entry_id\":2,\"reason\":\"paid from the owner's pocket\"}", &is_error),
                 "Voided entry 2.\n"
                 "2026-12-04 entry 2: VOIDED, was out 15.00 | expense/supplies | Ice Works | balance 100.00 | by Ana "
                 "Petrova 2026-12-04 20:00 | voided by Ana Petrova 2026-12-06 18:00: paid from the owner's pocket | "
                 "note: ice\n"
                 "Book balance now: 100.00 EUR.\n"
                 "To enter it again with the right values, call add_cash_entry with replaces_entry_id 2.\n");
    CHECK(test, !is_error);
    CHECK_EQ_U64(test, cwb_ledger()->voids[0].voided_by, CWB_ANA);
}

static void t_a_cyrillic_reason_of_52_bytes_is_kept(ctest_t *test) {
    static char arguments[256];
    CHECK(test, open_two_entries() && cwb_publish());
    strcpy(arguments, "{\"entry_id\":1,\"reason\":\"");
    strcat(arguments, cwb_repeat("Ш", 26));
    strcat(arguments, "\"}");
    CHECK(test, strstr(cwb_ok(VOID, arguments), cwb_repeat("Ш", 26)) != NULL);
}

static void t_a_second_void_names_the_first(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_two_entries() && cwb_publish());
    cwb_caller(CWB_BORIS);
    CHECK(test, cwb_ok(VOID, "{\"entry_id\":2,\"reason\":\"duplicate\"}") != NULL);
    cwb_caller(CWB_ANA);
    CHECK_EQ_STR(test, cwb_call(VOID, "{\"entry_id\":2,\"reason\":\"again\"}", &is_error),
                 "Refused: entry 2 is already voided (by Boris Kolev 2026-12-06 18:00: duplicate); nothing changed.\n");
    CHECK(test, is_error);
}

static void t_voiding_before_a_count_needs_the_flag(ctest_t *test) {
    bool is_error = false;
    CHECK(test, open_counted());
    CHECK_EQ_STR(test, cwb_call(VOID, "{\"entry_id\":2,\"reason\":\"duplicate\"}", &is_error),
                 "Refused: entry 2 lies before count 1 of 2026-12-05; voiding it changes that count's difference. "
                 "Give before_count true if that is intended. Nothing changed.\n");
    CHECK(test, is_error);
}

static void t_voiding_before_a_count_with_the_flag_shows_the_change(ctest_t *test) {
    CHECK(test, open_counted());
    CHECK_EQ_STR(test, cwb_ok(VOID, "{\"entry_id\":2,\"reason\":\"duplicate\",\"before_count\":true}"),
                 "Voided entry 2.\n"
                 "2026-12-04 entry 2: VOIDED, was out 15.00 | expense/supplies | Ice Works | balance 100.00 | by Ana "
                 "Petrova 2026-12-04 20:00 | voided by Ana Petrova 2026-12-06 18:00: duplicate | note: ice\n"
                 "Count 1 of 2026-12-05: difference now -10.00 (within 10.00: till change); it was +5.00. Its "
                 "correction entry 3 (in 5.00) still stands; void it if the difference is now explained.\n"
                 "Book balance now: 105.00 EUR.\n"
                 "To enter it again with the right values, call add_cash_entry with replaces_entry_id 2.\n");
    CHECK_EQ_U64(test, cwb_ledger()->voids[0].flags, LEDGER_SHARED_FLAG_BEFORE_COUNT);
}

static void t_a_count_before_the_voided_entry_is_not_listed_as_moved(ctest_t *test) {
    cwb_entry late = cwb_plain("2026-12-05", OUTGOING, 400);
    const char *text = NULL;
    late.counterparty = "Ice";
    late.note = "late ice";
    CHECK(test, open_two_entries() && cwb_stage_count("2026-12-05", 8500, true) == 1u);
    CHECK(test, cwb_stage_entry(&late) == 3u && cwb_publish());
    text = cwb_ok(VOID, "{\"entry_id\":3,\"reason\":\"duplicate\",\"before_count\":true}");
    CHECK(test, text != NULL && strstr(text, "\nCount ") == NULL);
    CHECK(test, strstr(text, "\nBook balance now: 85.00 EUR.\n") != NULL);
}

static void t_voiding_a_correction_entry_marks_the_count(ctest_t *test) {
    const char *text = NULL;
    CHECK(test, open_counted());
    text = cwb_ok(VOID, "{\"entry_id\":3,\"reason\":\"ice was paid twice\"}");
    CHECK(test, text != NULL && strstr(text, "\nBook balance now: 85.00 EUR.\n") != NULL);
    CHECK(test, strstr(text, " | correction of count 1 | voided by Ana Petrova ") != NULL);
}

static void t_a_full_list_of_voids_refuses_the_next(ctest_t *test) {
    bool is_error = false;
    CHECK(test, cwb_open());
    for (size_t index = 0; index <= LEDGER_SHARED_VOIDS_CAP; index++) {
        cwb_entry entry = cwb_plain("2026-12-05", INCOME_IN, 100);
        CHECK(test, cwb_stage_entry(&entry) == index + 1u);
        if (index < LEDGER_SHARED_VOIDS_CAP) CHECK(test, cwb_stage_void((uint32_t)index + 1u, CWB_ANA, cwb_local("2026-12-05", 21, 0), "x"));
    }
    CHECK(test, cwb_publish());
    CHECK_EQ_STR(test, cwb_call(VOID, "{\"entry_id\":513,\"reason\":\"x\"}", &is_error),
                 "Refused: the list of voided entries is full (512); nothing changed.\n");
    CHECK(test, is_error);
}

static void t_a_voided_till_booking_points_to_book_till_cash(ctest_t *test) {
    const char *text = NULL;
    cwb_receipt cash_ten = {MONEY_RECEIPT_SALE, 1000, 0};
    CHECK(test, cwb_open() && cwb_receipts(40, 3, "2026-12-03", &cash_ten) && cwb_taken(cwb_local("2026-12-05", 12, 0)));
    CHECK(test, strncmp(cwb_ok(MONEY_TOOL_BOOK_TILL_CASH, "{\"date\":\"2026-12-03\"}"), "Booked entry 1: in 30.00 ", 25) == 0);
    text = cwb_ok(VOID, "{\"entry_id\":1,\"reason\":\"booked too early\"}");
    CHECK(test, text != NULL && strstr(text, "\nBook balance now: 0.00 EUR.\nTo book the till cash of that night again, "
                                             "call book_till_cash with date 2026-12-03.\n") != NULL);
    CHECK(test, strstr(text, "replaces_entry_id") == NULL);
    CHECK(test, strncmp(cwb_ok(MONEY_TOOL_BOOK_TILL_CASH, "{\"date\":\"2026-12-03\"}"), "Booked entry 2: in 30.00 ", 25) == 0);
    CHECK_EQ_I64(test, money_ledger_shared_balance(cwb_ledger()), 3000);
}

static void t_a_voided_hand_made_till_entry_still_points_to_add_cash_entry(ctest_t *test) {
    CHECK(test, cwb_open());
    CHECK(test, strncmp(cwb_ok(MONEY_TOOL_ADD_CASH_ENTRY, "{\"date\":\"2026-12-03\",\"direction\":\"in\",\"till\":\"bar\","
                                                          "\"amount\":30,\"counterparty\":\"Bar till\",\"note\":"
                                                          "\"bar cash\"}"), "Added entry 1.", 14) == 0);
    CHECK(test, strstr(cwb_ok(VOID, "{\"entry_id\":1,\"reason\":\"typo\"}"),
                       "\nTo enter it again with the right values, call add_cash_entry with replaces_entry_id 1.\n") !=
                    NULL);
}

CTEST_SUITE("view_cash_write_void",
            {"a_voided_entry_stays_listed_and_counts_for_nothing", t_a_voided_entry_stays_listed_and_counts_for_nothing},
            {"a_cyrillic_reason_of_52_bytes_is_kept", t_a_cyrillic_reason_of_52_bytes_is_kept},
            {"a_second_void_names_the_first", t_a_second_void_names_the_first},
            {"voiding_before_a_count_needs_the_flag", t_voiding_before_a_count_needs_the_flag},
            {"voiding_before_a_count_with_the_flag_shows_the_change",
             t_voiding_before_a_count_with_the_flag_shows_the_change},
            {"a_count_before_the_voided_entry_is_not_listed_as_moved",
             t_a_count_before_the_voided_entry_is_not_listed_as_moved},
            {"voiding_a_correction_entry_marks_the_count", t_voiding_a_correction_entry_marks_the_count},
            {"a_full_list_of_voids_refuses_the_next", t_a_full_list_of_voids_refuses_the_next},
            {"a_voided_till_booking_points_to_book_till_cash", t_a_voided_till_booking_points_to_book_till_cash},
            {"a_voided_hand_made_till_entry_still_points_to_add_cash_entry",
             t_a_voided_hand_made_till_entry_still_points_to_add_cash_entry})
