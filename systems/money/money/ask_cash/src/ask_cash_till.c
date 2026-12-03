#include <stdbool.h>
#include <stdint.h>

#include "systems/money/money/ask_cash/src/ask_cash_glue.h"

static const char *const ask_cash_till_names[] = {"date", "before_count"};
static const char ask_cash_pos_cash[] = "POS cash";

enum { ASK_CASH_BOOKABLE = 0 };

static const args_field ask_cash_till_before = {.name = "before_count", .missing = NULL,
                                                .wrong = "before_count: give true or false.", .bad = NULL, .low = 0,
                                                .high = 0};

static void ask_cash_night_line(core_buf_t *text, const char *before, int32_t night, const char *after) {
    ask_cash_put(text, before);
    ask_cash_put_date(text, night);
    ask_cash_put(text, after);
}

static void ask_cash_no_cash(core_buf_t *text, int32_t night, const money_sales_shared_night *record) {
    ask_cash_night_line(text, "Nothing booked: the POS receipts of night ", night, " have no cash to book (cash ");
    ask_cash_put_cents(text, record->cash_cents);
    ask_cash_put(text, ", card ");
    ask_cash_put_cents(text, record->card_cents);
    ask_cash_put(text, ").");
}

static void ask_cash_already_booked(const ask_cash_run *run, int32_t night, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(run->ledger, entry);
    ask_cash_night_line(run->text, "Refused: the till cash of night ", night, " is already booked as entry ");
    core_buf_put_u64(run->text, entry);
    ask_cash_put(run->text, " (in ");
    ask_cash_put_cents(run->text, record == NULL ? 0 : record->amount_cents);
    ask_cash_put(run->text, "); void that entry first to book it again. Nothing changed.");
}

static void ask_cash_too_much(core_buf_t *text, int32_t night, int64_t cash) {
    ask_cash_night_line(text, "Refused: the POS cash of night ", night, " (");
    ask_cash_put_cents(text, cash);
    ask_cash_put(text, ") is more than one entry may hold (");
    ask_cash_put_cents(text, MONEY_ENTRY_MAX_CENTS);
    ask_cash_put(text, "); add it with add_cash_entry in parts. Nothing changed.");
}

static uint8_t ask_cash_night_refused(const ask_cash_run *run, int32_t night, const money_sales_shared_night *record) {
    if (record == NULL || record->source == MONEY_SOURCE_NONE) {
        ask_cash_night_line(run->text, "Nothing booked: night ", night, " has no POS receipts.");
        return MONEY_TILL_NO_RECEIPTS;
    }
    if (record->source == MONEY_SOURCE_TOTALS) {
        ask_cash_night_line(run->text, "Refused: night ", night,
                            " has only imported night totals (bar and door), no cash figure; add its till cash with "
                            "add_cash_entry. Nothing changed.");
        return MONEY_TILL_ONLY_TOTALS;
    }
    if (record->cash_cents > 0) return ASK_CASH_BOOKABLE;
    ask_cash_no_cash(run->text, night, record);
    return MONEY_TILL_NO_CASH;
}

static uint8_t ask_cash_bookable(const ask_cash_run *run, int32_t night, money_answered_cash_write *answered) {
    const money_sales_shared_night *record = money_sales_shared_night_of(run->sales, night);
    uint32_t booked = money_ledger_shared_till_entry(run->ledger, night);
    uint8_t refused = ask_cash_night_refused(run, night, record);
    if (refused != ASK_CASH_BOOKABLE) return refused;
    if (booked != 0u) {
        answered->subject = booked;
        ask_cash_already_booked(run, night, booked);
        return MONEY_TILL_ALREADY_BOOKED;
    }
    if (record->cash_cents <= MONEY_ENTRY_MAX_CENTS) return ASK_CASH_BOOKABLE;
    ask_cash_too_much(run->text, night, record->cash_cents);
    return MONEY_TILL_TOO_MUCH;
}

static void ask_cash_put_receipts(core_buf_t *text, uint64_t receipts) {
    core_buf_put_u64(text, receipts);
    ask_cash_put(text, receipts == 1u ? " POS receipt" : " POS receipts");
}

static core_str_t ask_cash_note(const ask_cash_run *run, int32_t night, const money_sales_shared_night *record) {
    uint64_t receipts = (uint64_t)record->receipts + record->refunds;
    core_buf_truncate(run->text, 0);
    ask_cash_put(run->text, "Cash of ");
    ask_cash_put_receipts(run->text, receipts);
    ask_cash_night_line(run->text, " of night ", night, ", refunds subtracted, tips recorded at the POS included.");
    if (!money_sales_shared_night_final(run->sales, night)) {
        ask_cash_put(run->text, " Night not final: receipts taken in up to ");
        ask_cash_put_local_time(run->text, money_sales_shared_taken_up_to(run->sales));
        ask_cash_put(run->text, ".");
    }
    if (core_buf_overflow(run->text) || core_buf_len(run->text) > MONEY_NOTE_MAX) return (core_str_t){NULL, 0};
    return core_buf_str(run->text);
}

static void ask_cash_book(const ask_cash_run *run, int32_t night, bool before_count) {
    const money_sales_shared_night *record = money_sales_shared_night_of(run->sales, night);
    ask_cash_draft draft = {.request = {.night = night, .amount_cents = (int32_t)record->cash_cents,
                                        .direction = LEDGER_SHARED_IN, .kind = LEDGER_SHARED_KIND_INCOME,
                                        .category = LEDGER_SHARED_CATEGORY_OPERATIONS, .till = MONEY_TILL_BOTH},
                            .counterparty = core_str_from_cstr(ask_cash_pos_cash), .before_count = before_count};
    draft.note = ask_cash_note(run, night, record);
    ask_cash_send_add(run, &draft);
}

void ask_cash_till(ask_cash_run *run) {
    money_answered_cash_write answered = {.outcome = MONEY_WRITE_NOT_BOOKED};
    int32_t night = 0;
    bool before_count = false;
    (void)ask_cash_keys(run, ask_cash_till_names, 2);
    if (ask_cash_write_date(run, "date: required.", &night) == ARGS_GIVEN) (void)ask_cash_write_night_ok(run, night);
    ask_cash_flag(run, &ask_cash_till_before, &before_count);
    if (args_failing(run->reader)) {
        ask_cash_refuse(run);
        return;
    }
    answered.night = night;
    answered.reason = ask_cash_bookable(run, night, &answered);
    if (answered.reason != ASK_CASH_BOOKABLE) {
        ask_cash_not_booked(run, &answered);
        return;
    }
    ask_cash_book(run, night, before_count);
}
