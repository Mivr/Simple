#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum { COUNT = MONEY_TOOL_RECORD_CASH_COUNT, VOID = MONEY_TOOL_VOID_CASH_ENTRY, ARGS_BYTES = 4096, NOTE_BYTES = 1024 };

static char arguments[ARGS_BYTES];
static char note[NOTE_BYTES];

static bool open_with_hundred(void) {
    cash_bench_entry entry = {.date = "2026-12-04", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 10000,
                              .counterparty = "Door till", .note = "door cash"};
    if (!cash_bench_start()) return false;
    cash_bench_now(cash_bench_local("2026-12-05", 23, 30));
    return cash_bench_add(&entry) == 1u;
}

static money_ledger_count counted(const char *date, int32_t cents, uint8_t flags) {
    money_ledger_count request = {.night = cash_bench_day(date), .counted_cents = cents, .flags = flags};
    return request;
}

static void t_a_count_of_a_total_settles_by_default(ctest_t *test) {
    money_ledger_count request = counted("2026-12-05", 10000, LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"total\":100}", &request, NULL));
}

static void t_a_count_of_pieces_names_each_denomination(ctest_t *test) {
    money_ledger_count request =
        counted("2026-12-05", 10500, LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE);
    request.pieces[3] = 2;
    request.pieces[6] = 1;
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"pieces\":{\"50\":2,\"5\":1}}", &request, NULL));
}

static void t_every_denomination_has_its_slot(ctest_t *test) {
    money_ledger_count request =
        counted("2026-12-05", 88801, LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE);
    for (uint8_t slot = 0; slot < MONEY_DENOMINATIONS; slot++) request.pieces[slot] = 1;
    request.coins_cents = 1;
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"pieces\":{\"500\":1,\"200\":1,\"100\":1,\"50\":1,\"20\":1,\"10\":1,\"5\":1,"
                                  "\"2\":1,\"1\":1},\"coins\":0.01,\"total\":888.01}",
                                  &request, NULL));
}

static void t_an_empty_pieces_object_counts_nothing(ctest_t *test) {
    money_ledger_count request = counted("2026-12-05", 0, LEDGER_SHARED_COUNT_HAS_PIECES | LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"pieces\":{}}", &request, NULL));
    CHECK(test, cash_bench_refused(COUNT, "{\"pieces\":{},\"total\":1}",
                                   "total: 1.00 does not match the pieces and coins, which make 0.00.\n"));
}

static void t_a_count_left_unbooked_keeps_the_book(ctest_t *test) {
    money_ledger_count request = counted("2026-12-05", 4000, 0);
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"total\":40,\"book_difference\":false}", &request, NULL));
}

static void t_a_count_of_an_earlier_night_is_sent_for_the_ledger(ctest_t *test) {
    money_ledger_count request = counted("2026-12-04", 10000, LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"date\":\"2026-12-04\",\"total\":100}", &request, NULL));
}

static void t_a_difference_larger_than_an_entry_is_sent_for_the_ledger(ctest_t *test) {
    money_ledger_count request = counted("2026-12-05", 2010001, LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"total\":20100.01}", &request, NULL));
}

static void t_a_count_night_defaults_to_the_night_before_at_five(ctest_t *test) {
    money_ledger_count early = counted("2026-12-05", 10000, LEDGER_SHARED_COUNT_SETTLE);
    money_ledger_count noon = counted("2026-12-06", 10000, LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, open_with_hundred());
    cash_bench_now(cash_bench_local("2026-12-06", 5, 0));
    CHECK(test, cash_bench_counts("{\"total\":100}", &early, NULL));
    cash_bench_now(cash_bench_local("2026-12-06", 12, 0));
    CHECK(test, cash_bench_counts("{\"total\":100}", &noon, NULL));
}

static void t_a_long_cyrillic_count_note_is_sent_whole(ctest_t *test) {
    money_ledger_count request = counted("2026-12-05", 10000, LEDGER_SHARED_COUNT_SETTLE);
    strcpy(note, cash_bench_repeat("пет ", 60));
    strcpy(arguments, "{\"total\":100,\"note\":\"");
    strcat(arguments, note);
    strcat(arguments, "\"}");
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts(arguments, &request, note));
}

static void t_an_empty_count_note_is_no_note(ctest_t *test) {
    money_ledger_count request = counted("2026-12-05", 10000, LEDGER_SHARED_COUNT_SETTLE);
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_counts("{\"total\":100,\"note\":\"\"}", &request, NULL));
}

static void t_a_void_carries_the_entry_and_the_reason(ctest_t *test) {
    money_ledger_void request = {.entry = 1};
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_voids("{\"entry_id\":1,\"reason\":\"typo\"}", &request, "typo"));
    request.flags = LEDGER_SHARED_FLAG_BEFORE_COUNT;
    CHECK(test, cash_bench_voids("{\"entry_id\":1,\"reason\":\"typo\",\"before_count\":true}", &request, "typo"));
}

static void t_a_cyrillic_reason_of_52_bytes_is_kept(ctest_t *test) {
    money_ledger_void request = {.entry = 1};
    strcpy(note, cash_bench_repeat("Ж", 26));
    strcpy(arguments, "{\"entry_id\":1,\"reason\":\"");
    strcat(arguments, note);
    strcat(arguments, "\"}");
    CHECK(test, open_with_hundred());
    CHECK(test, strlen(note) == 52u);
    CHECK(test, cash_bench_voids(arguments, &request, note));
}

static void t_a_voided_entry_is_sent_again_for_the_ledger(ctest_t *test) {
    money_ledger_void request = {.entry = 1};
    CHECK(test, open_with_hundred());
    CHECK(test, cash_bench_void(1, "first"));
    CHECK(test, cash_bench_voids("{\"entry_id\":1,\"reason\":\"again\"}", &request, "again"));
}

CTEST_SUITE("ask_cash_count",
            {"a_count_of_a_total_settles_by_default", t_a_count_of_a_total_settles_by_default},
            {"a_count_of_pieces_names_each_denomination", t_a_count_of_pieces_names_each_denomination},
            {"every_denomination_has_its_slot", t_every_denomination_has_its_slot},
            {"an_empty_pieces_object_counts_nothing", t_an_empty_pieces_object_counts_nothing},
            {"a_count_left_unbooked_keeps_the_book", t_a_count_left_unbooked_keeps_the_book},
            {"a_count_of_an_earlier_night_is_sent_for_the_ledger", t_a_count_of_an_earlier_night_is_sent_for_the_ledger},
            {"a_difference_larger_than_an_entry_is_sent_for_the_ledger",
             t_a_difference_larger_than_an_entry_is_sent_for_the_ledger},
            {"a_count_night_defaults_to_the_night_before_at_five",
             t_a_count_night_defaults_to_the_night_before_at_five},
            {"a_long_cyrillic_count_note_is_sent_whole", t_a_long_cyrillic_count_note_is_sent_whole},
            {"an_empty_count_note_is_no_note", t_an_empty_count_note_is_no_note},
            {"a_void_carries_the_entry_and_the_reason", t_a_void_carries_the_entry_and_the_reason},
            {"a_cyrillic_reason_of_52_bytes_is_kept", t_a_cyrillic_reason_of_52_bytes_is_kept},
            {"a_voided_entry_is_sent_again_for_the_ledger", t_a_voided_entry_is_sent_again_for_the_ledger})
