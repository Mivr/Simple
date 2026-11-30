#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const char *const till_names[] = {"date", "before_count"};
static const char pos_cash[] = "POS cash";

static bool till_args(const ledgertool_ctx_t *ctx, const json_value_t *args, int32_t *night, bool *before_count,
                      core_buf_t *text) {
    *before_count = false;
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, till_names, sizeof till_names / sizeof till_names[0], text)) return false;
    if (!ledgertool_required(ledgertool_arg_write_night(ctx, args, night, text), "date", text)) return false;
    if (!ledgertool_write_night_ok(ctx, *night, text)) return false;
    return ledgertool_arg_bool(args, "before_count", before_count, text) != LEDGERTOOL_ARG_BAD;
}

static void put_night_line(core_buf_t *text, const char *before, int32_t night, const char *after) {
    ledgertool_put(text, before);
    ledgertool_put_date(text, night);
    ledgertool_put_line(text, after);
}

static void put_no_cash(core_buf_t *text, int32_t night, const sales_night_t *record) {
    ledgertool_put(text, "Nothing booked: the POS receipts of night ");
    ledgertool_put_date(text, night);
    ledgertool_put(text, " have no cash to book (cash ");
    ledgertool_put_cents(text, record->cash_cents);
    ledgertool_put(text, ", card ");
    ledgertool_put_cents(text, record->card_cents);
    ledgertool_put_line(text, ").");
}

static void put_already_booked(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t night, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    ledgertool_put(text, "Refused: the till cash of night ");
    ledgertool_put_date(text, night);
    ledgertool_put(text, " is already booked as entry ");
    ledgertool_put_u64(text, entry);
    ledgertool_put(text, " (in ");
    ledgertool_put_cents(text, record == NULL ? 0 : record->amount_cents);
    ledgertool_put_line(text, "); void that entry first to book it again. Nothing changed.");
}

static void put_too_much(core_buf_t *text, int32_t night, int64_t cash) {
    ledgertool_put(text, "Refused: the POS cash of night ");
    ledgertool_put_date(text, night);
    ledgertool_put(text, " (");
    ledgertool_put_cents(text, cash);
    ledgertool_put(text, ") is more than one entry may hold (");
    ledgertool_put_cents(text, LEDGER_ENTRY_MAX_CENTS);
    ledgertool_put_line(text, "); add it with add_cash_entry in parts. Nothing changed.");
}

static bool bookable(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t night, bool *is_error) {
    const sales_night_t *record = sales_night(ctx->sales, night);
    uint32_t booked = ledger_till_entry(ctx->ledger, night);
    *is_error = true;
    if (record == NULL || record->source == SALES_SOURCE_NONE) {
        put_night_line(text, "Nothing booked: night ", night, " has no POS receipts.");
        *is_error = false;
    } else if (record->source == SALES_SOURCE_TOTALS) {
        put_night_line(text, "Refused: night ", night, " has only imported night totals (bar and door), no cash "
                                                       "figure; add its till cash with add_cash_entry. Nothing "
                                                       "changed.");
    } else if (record->cash_cents <= 0) {
        put_no_cash(text, night, record);
        *is_error = false;
    } else if (booked != 0) {
        put_already_booked(text, ctx, night, booked);
    } else if (record->cash_cents > LEDGER_ENTRY_MAX_CENTS) {
        put_too_much(text, night, record->cash_cents);
    } else {
        return true;
    }
    return false;
}

static void put_taken_up_to(core_buf_t *text, const ledgertool_ctx_t *ctx, const char *before, const char *after) {
    ledgertool_put(text, before);
    ledgertool_put_local_time(text, sales_taken_up_to(ctx->sales));
    ledgertool_put(text, after);
}

static core_str_t make_note(ledgertool_ctx_t *ctx, int32_t night, const sales_night_t *record, bool final) {
    core_buf_t note;
    uint64_t receipts = (uint64_t)record->receipts + record->refunds;
    if (!core_buf_init(&note, ctx->note, sizeof ctx->note)) return core_str_from_cstr("");
    ledgertool_put(&note, "Cash of ");
    ledgertool_put_count(&note, receipts, "POS receipt", "POS receipts");
    ledgertool_put(&note, " of night ");
    ledgertool_put_date(&note, night);
    ledgertool_put(&note, ", refunds subtracted, tips recorded at the POS included.");
    if (!final) put_taken_up_to(&note, ctx, " Night not final: receipts taken in up to ", ".");
    return core_buf_overflow(&note) ? core_str_from_cstr("") : core_buf_str(&note);
}

static void fill_entry(const ledgertool_ctx_t *ctx, ledger_entry_t *entry, int32_t night, int64_t cash,
                       bool before_count) {
    memset(entry, 0, sizeof *entry);
    entry->night = night;
    entry->amount_cents = (int32_t)cash;
    entry->recorded_by = ctx->env.call->person;
    entry->recorded_utc = ledgertool_now(ctx);
    entry->direction = LEDGER_IN;
    entry->kind = LEDGER_KIND_INCOME;
    entry->category = LEDGER_CATEGORY_OPERATIONS;
    entry->till = LEDGER_TILL_BOTH;
    entry->flags = before_count ? LEDGER_FLAG_BEFORE_COUNT : 0;
    memcpy(entry->counterparty, pos_cash, sizeof pos_cash - 1u);
}

static void put_booked(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_entry_t *entry, uint32_t id,
                       bool final) {
    ledgertool_put(text, "Booked entry ");
    ledgertool_put_u64(text, id);
    ledgertool_put(text, ": in ");
    ledgertool_put_cents(text, entry->amount_cents);
    ledgertool_put(text, " from the POS cash of night ");
    ledgertool_put_date(text, entry->night);
    ledgertool_put(text, " (");
    ledgertool_put_weekday(text, entry->night);
    ledgertool_put_line(text, ").");
    if (!final) {
        put_taken_up_to(text, ctx, "The night is not final yet: receipts taken in up to ",
                        "; later receipts are not included.\n");
    }
}

static bool book(core_buf_t *text, ledgertool_ctx_t *ctx, int32_t night, bool before_count) {
    const sales_night_t *record = sales_night(ctx->sales, night);
    bool final = sales_night_final(ctx->sales, night);
    core_str_t note = make_note(ctx, night, record, final);
    ledger_entry_t entry;
    ledgertool_result_t result;
    ledgertool_watch_t watch;
    bool note_ok;
    fill_entry(ctx, &entry, night, record->cash_cents, before_count);
    entry.note_len = (uint16_t)note.len;
    note_ok = ledgertool_book(ctx, &entry, note, before_count, &result, &watch);
    if (result.outcome == LEDGERTOOL_NOT_RECORDED) {
        ledgertool_put_line(text, "Not added: the change could not be recorded.");
    } else if (result.outcome == LEDGERTOOL_REFUSED) {
        ledgertool_put_entry_refusal(text, ctx, &entry, result.reason);
    } else {
        put_booked(text, ctx, &entry, result.id, final);
        ledgertool_put_entry_after(text, ctx, result.id, &watch, note_ok);
        return false;
    }
    return true;
}

bool ledgertool_book_till_cash(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    int32_t night = 0;
    bool before_count = false;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (till_args(bound, args, &night, &before_count, text) && bookable(text, bound, night, is_error)) {
        *is_error = book(text, bound, night, before_count);
    }
    return !core_buf_overflow(text);
}
