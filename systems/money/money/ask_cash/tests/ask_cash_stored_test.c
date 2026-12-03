#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/money/ask_cash/tests/ask_cash_bench.h"

enum { ADD = MONEY_TOOL_ADD_CASH_ENTRY, TILL = MONEY_TOOL_BOOK_TILL_CASH, VOID = MONEY_TOOL_VOID_CASH_ENTRY };

static const char write_night[] = "date: give a night as YYYY-MM-DD between 2000-01-01 and the current night, "
                                  "2026-12-06.\n";
static const cash_bench_receipt cash_ten = {MONEY_REG_BAR, MONEY_RECEIPT_SALE, 1000, 0};

static money_ledger_shared_record *stored_entry(void) {
    cash_bench_entry entry = {.date = "2026-12-03", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .amount_cents = 500,
                              .counterparty = "Door", .note = "door cash"};
    if (!cash_bench_start() || cash_bench_add(&entry) != 1u) return NULL;
    return &cash_bench_ledger()->entries[0];
}

static money_sales_shared_night *stored_night(void) {
    money_sales_shared_sales *sales = cash_bench_sales();
    if (!cash_bench_receipts(30, 1, "2026-12-03", &cash_ten) || sales->n_nights != 1u) return NULL;
    if (!cash_bench_taken(cash_bench_local("2026-12-05", 12, 0))) return NULL;
    return &sales->nights[0];
}

static cash_bench_added copied(int32_t night, int32_t amount_cents) {
    cash_bench_added added = cash_bench_entry_of(night, LEDGER_SHARED_IN, amount_cents);
    added.request.replaces = 1;
    added.counterparty = "Door";
    added.note = "door cash";
    return added;
}

static money_answered_cash_write not_booked(uint8_t reason, uint32_t subject) {
    money_answered_cash_write answered = {.night = cash_bench_day("2026-12-03"), .reason = reason, .subject = subject};
    return answered;
}

static void t_a_replaced_entry_of_an_unknown_kind_is_refused(ctest_t *test) {
    static const uint8_t kinds[] = {LEDGER_SHARED_KIND_SLOTS, 200, UINT8_MAX};
    for (size_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        money_ledger_shared_record *record = stored_entry();
        CHECK(test, record != NULL);
        if (record == NULL) return;
        record->kind = kinds[index];
        CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1}", "kind: not a known kind.\n"));
        CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1,\"direction\":\"in\"}", "kind: not a known kind.\n"));
    }
}

static void t_a_given_kind_hides_an_unknown_stored_kind(ctest_t *test) {
    money_ledger_shared_record *record = stored_entry();
    cash_bench_added added = copied(cash_bench_day("2026-12-03"), 500);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    record->kind = UINT8_MAX;
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1,\"kind\":\"income\"}", &added));
}

static void t_a_stored_night_outside_the_century_is_refused(ctest_t *test) {
    static const int32_t nights[] = {INT32_MIN, -1, 0, MONEY_NIGHT_MIN - 1, CASH_BENCH_NIGHT + 1, INT32_MAX};
    for (size_t index = 0; index < sizeof nights / sizeof nights[0]; index++) {
        money_ledger_shared_record *record = stored_entry();
        CHECK(test, record != NULL);
        if (record == NULL) return;
        record->night = nights[index];
        CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1}", write_night));
    }
}

static void t_a_stored_amount_is_sent_for_the_ledger_to_judge(ctest_t *test) {
    static const int32_t amounts[] = {INT32_MIN, -1, 0, MONEY_ENTRY_MAX_CENTS + 1, INT32_MAX};
    for (size_t index = 0; index < sizeof amounts / sizeof amounts[0]; index++) {
        money_ledger_shared_record *record = stored_entry();
        cash_bench_added added = copied(cash_bench_day("2026-12-03"), amounts[index]);
        CHECK(test, record != NULL);
        if (record == NULL) return;
        record->amount_cents = amounts[index];
        CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1}", &added));
    }
}

static void t_a_stored_direction_or_category_out_of_range_is_refused(ctest_t *test) {
    money_ledger_shared_record *record = stored_entry();
    CHECK(test, record != NULL);
    if (record == NULL) return;
    record->direction = UINT8_MAX;
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1}", "direction: an entry of kind income is always in.\n"));
    record->direction = LEDGER_SHARED_IN;
    record->category = UINT8_MAX;
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1}",
                                   "category: an entry of kind income takes operations.\n"));
    record->category = LEDGER_SHARED_CATEGORY_OPERATIONS;
    record->kind = LEDGER_SHARED_KIND_TRANSFER;
    record->category = 0;
    CHECK(test, cash_bench_refused(ADD, "{\"replaces_entry_id\":1}",
                                   "category: required for kind transfer: owner_transfer, staff_advance or "
                                   "pass_through.\n"));
}

static void t_stored_text_lengths_are_bounded_before_copying(ctest_t *test) {
    money_ledger_shared_record *record = stored_entry();
    money_ledger_shared_ledger *ledger = cash_bench_ledger();
    cash_bench_added added = copied(cash_bench_day("2026-12-03"), 500);
    CHECK(test, record != NULL);
    if (record == NULL) return;
    memset(ledger->pool, 'q', 2048);
    ledger->entry_text[0].counterparty_len = UINT8_MAX;
    ledger->entry_text[0].note_len = MONEY_NOTE_MAX + 1u;
    added.counterparty = cash_bench_repeat("q", MONEY_COUNTERPARTY_MAX);
    added.note = NULL;
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1}", &added));
    ledger->entry_text[0].offset = UINT32_MAX;
    added.counterparty = NULL;
    CHECK(test, cash_bench_adds(ADD, "{\"replaces_entry_id\":1}", &added));
}

static void t_a_count_of_entries_past_the_table_reaches_only_the_table(ctest_t *test) {
    money_ledger_void request = {.entry = MONEY_ENTRIES_CAP};
    CHECK(test, stored_entry() != NULL);
    cash_bench_ledger()->n_entries = UINT32_MAX;
    CHECK(test, cash_bench_voids("{\"entry_id\":6144,\"reason\":\"x\"}", &request, "x"));
    CHECK(test, cash_bench_refused(VOID, "{\"entry_id\":6145,\"reason\":\"x\"}",
                                   "entry_id: give a whole number from 1 to 6144.\n"));
}

static void t_stored_till_cash_extremes_are_named_exactly(ctest_t *test) {
    money_answered_cash_write too_much = not_booked(MONEY_TILL_TOO_MUCH, 0);
    money_answered_cash_write no_cash = not_booked(MONEY_TILL_NO_CASH, 0);
    money_sales_shared_night *night = cash_bench_start() ? stored_night() : NULL;
    CHECK(test, night != NULL);
    if (night == NULL) return;
    night->cash_cents = INT64_MAX;
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &too_much,
                                      "Refused: the POS cash of night 2026-12-03 (92233720368547758.07) is more than "
                                      "one entry may hold (20000.00); add it with add_cash_entry in parts. Nothing "
                                      "changed.\n"));
    night->cash_cents = INT64_MIN;
    night->card_cents = INT64_MAX;
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &no_cash,
                                      "Nothing booked: the POS receipts of night 2026-12-03 have no cash to book (cash "
                                      "-92233720368547758.08, card 92233720368547758.07).\n"));
}

static void t_stored_receipt_counts_and_marks_are_bounded(ctest_t *test) {
    money_sales_shared_night *night = cash_bench_start() ? stored_night() : NULL;
    cash_bench_added added = cash_bench_entry_of(cash_bench_day("2026-12-03"), LEDGER_SHARED_IN, 1000);
    added.request.till = LEDGER_SHARED_TILL_BOTH;
    added.counterparty = "POS cash";
    added.note = "Cash of 8589934590 POS receipts of night 2026-12-03, refunds subtracted, tips recorded at the POS "
                 "included. Night not final: receipts taken in up to 1970-01-01 02:00.";
    CHECK(test, night != NULL);
    if (night == NULL) return;
    night->receipts = UINT32_MAX;
    night->refunds = UINT32_MAX;
    cash_bench_sales()->taken_up_to_utc = INT64_MIN;
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
    cash_bench_sales()->taken_up_to_utc = INT64_MAX;
    added.note = "Cash of 8589934590 POS receipts of night 2026-12-03, refunds subtracted, tips recorded at the POS "
                 "included.";
    CHECK(test, cash_bench_adds(TILL, "{\"date\":\"2026-12-03\"}", &added));
}

static void t_a_stored_unknown_source_is_read_as_receipts(ctest_t *test) {
    money_sales_shared_night *night = cash_bench_start() ? stored_night() : NULL;
    money_answered_cash_write booked = not_booked(MONEY_TILL_ALREADY_BOOKED, 1);
    cash_bench_entry entry = {.date = "2026-12-03", .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                              .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .till = LEDGER_SHARED_TILL_DOOR,
                              .amount_cents = 1};
    CHECK(test, night != NULL && cash_bench_add(&entry) == 1u);
    if (night == NULL) return;
    night->source = UINT8_MAX;
    cash_bench_ledger()->entries[0].amount_cents = INT32_MIN;
    CHECK(test, cash_bench_not_booked("{\"date\":\"2026-12-03\"}", &booked,
                                      "Refused: the till cash of night 2026-12-03 is already booked as entry 1 (in "
                                      "-21474836.48); void that entry first to book it again. Nothing changed.\n"));
}

CTEST_SUITE("ask_cash_stored",
            {"a_replaced_entry_of_an_unknown_kind_is_refused", t_a_replaced_entry_of_an_unknown_kind_is_refused},
            {"a_given_kind_hides_an_unknown_stored_kind", t_a_given_kind_hides_an_unknown_stored_kind},
            {"a_stored_night_outside_the_century_is_refused", t_a_stored_night_outside_the_century_is_refused},
            {"a_stored_amount_is_sent_for_the_ledger_to_judge", t_a_stored_amount_is_sent_for_the_ledger_to_judge},
            {"a_stored_direction_or_category_out_of_range_is_refused",
             t_a_stored_direction_or_category_out_of_range_is_refused},
            {"stored_text_lengths_are_bounded_before_copying", t_stored_text_lengths_are_bounded_before_copying},
            {"a_count_of_entries_past_the_table_reaches_only_the_table",
             t_a_count_of_entries_past_the_table_reaches_only_the_table},
            {"stored_till_cash_extremes_are_named_exactly", t_stored_till_cash_extremes_are_named_exactly},
            {"stored_receipt_counts_and_marks_are_bounded", t_stored_receipt_counts_and_marks_are_bounded},
            {"a_stored_unknown_source_is_read_as_receipts", t_a_stored_unknown_source_is_read_as_receipts})
