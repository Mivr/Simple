#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

enum { KEY_DIGITS_MAX = 3 };

static const char *const count_names[] = {"date", "pieces", "coins", "total", "book_difference", "note"};

typedef struct {
    bool pieces_given, coins_given, total_given, settle;
    int64_t total_cents;
    core_str_t note;
} count_draft_t;

static size_t denomination_of(core_str_t key) {
    uint32_t euro = 0;
    size_t at, slot;
    if (key.len == 0 || key.len > KEY_DIGITS_MAX || key.ptr[0] == '0') return LEDGER_DENOMINATIONS;
    for (at = 0; at < key.len; at++) {
        if (key.ptr[at] < '0' || key.ptr[at] > '9') return LEDGER_DENOMINATIONS;
        euro = euro * 10u + (uint32_t)(key.ptr[at] - '0');
    }
    for (slot = 0; slot < LEDGER_DENOMINATIONS; slot++) {
        if ((int64_t)euro * LEDGERTOOL_CENTS_PER_EURO == ledger_denomination_cents[slot]) return slot;
    }
    return LEDGER_DENOMINATIONS;
}

static bool pieces_from(const json_value_t *pieces, ledger_count_t *request) {
    size_t at;
    if (json_type(pieces) != JSON_OBJECT) return false;
    for (at = 0; at < json_len(pieces); at++) {
        size_t slot = denomination_of(json_key_at(pieces, at));
        uint32_t number = 0;
        if (slot == LEDGER_DENOMINATIONS) return false;
        if (!ledgertool_whole_number(json_at(pieces, at), LEDGER_PIECES_MAX, &number)) return false;
        request->pieces[slot] = (uint16_t)number;
    }
    return true;
}

static bool read_pieces(const json_value_t *args, ledger_count_t *request, count_draft_t *draft, core_buf_t *text) {
    const json_value_t *pieces = ledgertool_arg(args, "pieces");
    if (pieces == NULL) return true;
    draft->pieces_given = true;
    if (pieces_from(pieces, request)) return true;
    return ledgertool_fail(text, "pieces: give an object from denomination (500, 200, 100, 50, 20, 10, 5, 2, 1) to a "
                                 "whole number of pieces from 0 to 9999.");
}

static bool read_amounts(const json_value_t *args, ledger_count_t *request, count_draft_t *draft, core_buf_t *text) {
    int64_t coins = 0;
    ledgertool_arg_t got = ledgertool_arg_count_euro(args, "coins", &coins, text);
    if (got == LEDGERTOOL_ARG_BAD) return false;
    draft->coins_given = got == LEDGERTOOL_ARG_GIVEN;
    request->coins_cents = (int32_t)coins;
    got = ledgertool_arg_count_euro(args, "total", &draft->total_cents, text);
    if (got == LEDGERTOOL_ARG_BAD) return false;
    draft->total_given = got == LEDGERTOOL_ARG_GIVEN;
    return true;
}

static bool read_rest(const json_value_t *args, count_draft_t *draft, core_buf_t *text) {
    ledgertool_arg_t got = ledgertool_arg_bool(args, "book_difference", &draft->settle, text);
    if (got == LEDGERTOOL_ARG_BAD) return false;
    if (got == LEDGERTOOL_ARG_ABSENT) draft->settle = true;
    got = ledgertool_arg_text(args, "note", 0, LEDGER_NOTE_MAX, &draft->note);
    if (got != LEDGERTOOL_ARG_BAD) return true;
    return ledgertool_fail(text, "note: give at most 768 bytes of text without line breaks.");
}

static int64_t pieces_sum(const ledger_count_t *request) {
    int64_t sum = request->coins_cents;
    size_t slot;
    for (slot = 0; slot < LEDGER_DENOMINATIONS; slot++) {
        sum += (int64_t)request->pieces[slot] * ledger_denomination_cents[slot];
    }
    return sum;
}

static bool put_mismatch(core_buf_t *text, int64_t total, int64_t sum) {
    ledgertool_put(text, "total: ");
    ledgertool_put_cents(text, total);
    ledgertool_put(text, " does not match the pieces and coins, which make ");
    ledgertool_put_cents(text, sum);
    return ledgertool_fail(text, ".");
}

static bool settle_counted(ledger_count_t *request, const count_draft_t *draft, core_buf_t *text) {
    int64_t sum;
    if (!draft->pieces_given && !draft->coins_given && !draft->total_given) {
        return ledgertool_fail(text, "give pieces, coins or total.");
    }
    if (!draft->pieces_given && !draft->coins_given) {
        request->counted_cents = (int32_t)draft->total_cents;
        return true;
    }
    sum = pieces_sum(request);
    if (sum > LEDGER_COUNT_MAX_CENTS) return ledgertool_fail(text, "pieces, coins: together above 100000.00.");
    if (draft->total_given && draft->total_cents != sum) return put_mismatch(text, draft->total_cents, sum);
    request->counted_cents = (int32_t)sum;
    request->flags = LEDGER_COUNT_HAS_PIECES;
    return true;
}

static bool count_args(const ledgertool_ctx_t *ctx, const json_value_t *args, ledger_count_t *request,
                       count_draft_t *draft, core_buf_t *text) {
    ledgertool_arg_t got;
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, count_names, sizeof count_names / sizeof count_names[0], text)) return false;
    got = ledgertool_arg_write_night(ctx, args, &request->night, text);
    if (got == LEDGERTOOL_ARG_BAD) return false;
    if (got == LEDGERTOOL_ARG_ABSENT) request->night = ledgertool_current_night(ctx);
    if (!ledgertool_write_night_ok(ctx, request->night, text)) return false;
    if (!read_pieces(args, request, draft, text) || !read_amounts(args, request, draft, text)) return false;
    if (!read_rest(args, draft, text) || !settle_counted(request, draft, text)) return false;
    if (draft->settle) request->flags = (uint8_t)(request->flags | LEDGER_COUNT_SETTLE);
    request->recorded_by = ctx->env.call->person;
    request->counted_utc = ledgertool_now(ctx);
    request->note_len = (uint16_t)draft->note.len;
    return true;
}

static void put_full(core_buf_t *text, const ledgertool_ctx_t *ctx) {
    ledger_space_t space;
    if (ledger_space(ctx->ledger, ctx->texts, &space) && space.counts_free == 0) {
        ledgertool_put(text, "Refused: the list of cash counts is full (");
        ledgertool_put_u64(text, LEDGER_COUNTS_CAP);
        ledgertool_put_line(text, "); nothing changed.");
        return;
    }
    ledgertool_put(text, "Refused: the cash ledger is full (");
    ledgertool_put_u64(text, LEDGER_ENTRIES_CAP);
    ledgertool_put_line(text, " entries), so the difference cannot be booked; record the count with book_difference "
                              "false. Nothing changed.");
}

static uint64_t difference_size(const ledgertool_ctx_t *ctx, const ledger_count_t *request) {
    int64_t difference = (int64_t)request->counted_cents - ledger_balance(ctx->ledger);
    return difference < 0 ? (uint64_t)0 - (uint64_t)difference : (uint64_t)difference;
}

static void put_other(core_buf_t *text, uint8_t reason) {
    ledgertool_put(text, "Refused: the count is not valid (reason ");
    ledgertool_put_u64(text, reason);
    ledgertool_put_line(text, "); nothing changed.");
}

static void put_refusal(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_t *request, uint8_t reason) {
    uint64_t size = difference_size(ctx, request);
    if (reason == LEDGER_REJECT_COUNT_NOT_LAST) {
        ledgertool_put(text, "Refused: the cash ledger already has lines for a later night (up to ");
        ledgertool_put_date(text, ledgertool_last_night_not_voided(ctx));
        ledgertool_put_line(text, "); a count can only go at the end. Nothing changed.");
    } else if (reason == LEDGER_REJECT_FULL) {
        put_full(text, ctx);
    } else if (reason == LEDGER_REJECT_BAD_AMOUNT && (request->flags & LEDGER_COUNT_SETTLE) != 0 &&
               size > LEDGER_ENTRY_MAX_CENTS) {
        ledgertool_put(text, "Refused: the difference (");
        ledgertool_put_cents(text, (int64_t)size);
        ledgertool_put(text, ") is larger than one entry may be (");
        ledgertool_put_cents(text, LEDGER_ENTRY_MAX_CENTS);
        ledgertool_put_line(text, "); record the count with book_difference false. Nothing changed.");
    } else if (reason == LEDGER_REJECT_TEXTS_FULL) {
        ledgertool_put_texts_full(text, "record the count without a note.");
    } else {
        put_other(text, reason);
    }
}

static void put_settlement(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_view_t *view) {
    const ledger_count_t *count = ledger_count(ctx->ledger, view->count);
    const ledger_record_t *correction = ledger_entry(ctx->ledger, count->correction_entry);
    if (correction != NULL) {
        ledgertool_put(text, "Booked the difference as correction entry ");
        ledgertool_put_u64(text, count->correction_entry);
        ledgertool_put(text, ": ");
        ledgertool_put_direction(text, correction->direction);
        ledgertool_put(text, " ");
        ledgertool_put_cents(text, correction->amount_cents);
        ledgertool_put_line(text, "; the book now follows the count.");
    } else if (view->difference_cents == 0) {
        ledgertool_put_line(text, "The count matches the book; nothing to book.");
    } else {
        ledgertool_put(text, "The difference was not booked; the book stays at ");
        ledgertool_put_cents(text, view->book_cents);
        ledgertool_put_line(text, ".");
    }
}

static void put_recorded(core_buf_t *text, ledgertool_ctx_t *ctx, uint32_t count, bool note_ok) {
    ledger_count_view_t view;
    ledgertool_put(text, "Recorded count ");
    ledgertool_put_u64(text, count);
    ledgertool_put_line(text, ".");
    if (ledger_count_view(ctx->ledger, count, &view)) {
        ledgertool_put_count_line(text, ctx, &view);
        ledgertool_put(text, "\n");
        put_settlement(text, ctx, &view);
    }
    ledgertool_put_note_warning(text, note_ok);
    ledgertool_put_balance_now(text, ctx);
    ledgertool_put_nearly_full(text, ctx);
}

static bool answer(core_buf_t *text, ledgertool_ctx_t *ctx, const ledger_count_t *request, core_str_t note) {
    ledgertool_result_t result = ledgertool_submit(ctx, LEDGER_RECORD_COUNT, request, sizeof *request,
                                                   LEDGER_COUNT_RECORDED);
    bool note_ok;
    if (result.outcome == LEDGERTOOL_NOT_RECORDED) {
        ledgertool_put_line(text, "Not recorded: the change could not be recorded.");
        return true;
    }
    if (result.outcome == LEDGERTOOL_REFUSED) {
        put_refusal(text, ctx, request, result.reason);
        return true;
    }
    note_ok = ledgertool_send_note(ctx, result.id, LEDGER_TEXT_COUNT_NOTE, note);
    put_recorded(text, ctx, result.id, note_ok);
    return false;
}

bool ledgertool_record_cash_count(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    ledger_count_t request;
    count_draft_t draft;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    memset(&request, 0, sizeof request);
    memset(&draft, 0, sizeof draft);
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (count_args(bound, args, &request, &draft, text)) {
        *is_error = answer(text, bound, &request, draft.note);
    }
    return !core_buf_overflow(text);
}
