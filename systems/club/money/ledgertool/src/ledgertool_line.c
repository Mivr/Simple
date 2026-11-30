#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static void put_head(core_buf_t *text, int32_t night, const char *what, uint32_t id) {
    ledgertool_put_date(text, night);
    ledgertool_put(text, what);
    ledgertool_put_u64(text, id);
    ledgertool_put(text, ": ");
}

static void put_till(core_buf_t *text, uint8_t till) {
    if (till == LEDGER_TILL_NONE) return;
    ledgertool_put(text, " | till ");
    if (till == LEDGER_TILL_DOOR) ledgertool_put(text, "door");
    if (till == LEDGER_TILL_BAR) ledgertool_put(text, "bar");
    if (till == LEDGER_TILL_BOTH) ledgertool_put(text, "both registers (POS)");
}

static void put_movement(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_view_t *view,
                         const ledger_record_t *record) {
    core_str_t counterparty = ledger_counterparty(ctx->texts, view->entry);
    if ((record->flags & LEDGER_FLAG_VOIDED) != 0) ledgertool_put(text, "VOIDED, was ");
    ledgertool_put_direction(text, record->direction);
    ledgertool_put(text, " ");
    ledgertool_put_cents(text, record->amount_cents);
    ledgertool_put(text, " | ");
    ledgertool_put_str(text, ledger_kind_name(record->kind));
    ledgertool_put(text, "/");
    ledgertool_put_str(text, ledger_category_name(record->category));
    put_till(text, record->till);
    ledgertool_put(text, " | ");
    if (counterparty.len == 0) ledgertool_put(text, "(none)");
    ledgertool_put_str(text, counterparty);
    ledgertool_put(text, " | balance ");
    ledgertool_put_cents(text, view->balance_cents);
}

static void put_imported_row(core_buf_t *text, int32_t night, uint32_t import_key) {
    ledgertool_put(text, "imported (row ");
    ledgertool_put_date(text, night);
    ledgertool_put(text, " #");
    ledgertool_put_u64(text, import_key);
    ledgertool_put(text, ")");
}

static void put_entry_recorded(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_record_t *record) {
    ledgertool_put(text, " | ");
    if ((record->flags & LEDGER_FLAG_IMPORTED) == 0) {
        ledgertool_put(text, "by ");
        ledgertool_put_person(text, ctx, record->recorded_by);
        ledgertool_put(text, " ");
        ledgertool_put_local_time(text, record->recorded_utc);
    } else if ((record->flags & LEDGER_FLAG_FROM_COUNT) != 0) {
        ledgertool_put(text, "imported");
    } else if (record->kind == LEDGER_KIND_OPENING) {
        ledgertool_put(text, "imported (opening balance)");
    } else {
        put_imported_row(text, record->night, record->import_key);
    }
}

static void put_reference(core_buf_t *text, const char *label, uint32_t id) {
    if (id == 0) return;
    ledgertool_put(text, label);
    ledgertool_put_u64(text, id);
}

static void put_voided(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t entry) {
    const ledger_void_record_t *voided = ledger_void(ctx->ledger, entry);
    if (voided == NULL) return;
    ledgertool_put(text, " | voided by ");
    ledgertool_put_person(text, ctx, voided->voided_by);
    ledgertool_put(text, " ");
    ledgertool_put_local_time(text, voided->voided_utc);
    ledgertool_put(text, ": ");
    ledgertool_put_str(text, ledger_void_reason(ctx->ledger, ctx->texts, entry));
    put_reference(text, "; replaced by entry ", voided->replaced_by);
}

static void put_note(core_buf_t *text, uint16_t note_len, bool complete, core_str_t note) {
    if (note_len == 0) return;
    if (!complete) {
        ledgertool_put(text, " | note incomplete");
        return;
    }
    ledgertool_put(text, " | note: ");
    ledgertool_put_str(text, note);
}

void ledgertool_put_entry_line(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_view_t *view) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, view->entry);
    if (record == NULL) return;
    put_head(text, record->night, " entry ", view->entry);
    put_movement(text, ctx, view, record);
    put_entry_recorded(text, ctx, record);
    if ((record->flags & LEDGER_FLAG_PROVISIONAL) != 0) ledgertool_put(text, " | provisional");
    put_reference(text, " | replaces entry ", ledger_replaced_entry(ctx->ledger, view->entry));
    put_reference(text, " | correction of count ", ledger_corrected_count(ctx->ledger, view->entry));
    put_voided(text, ctx, view->entry);
    put_note(text, ledgertool_note_len(ctx, view->entry), ledger_note_complete(ctx->texts, view->entry),
             ledger_note(ctx->texts, view->entry));
    ledgertool_put(text, "\n");
}

static void put_piece(core_buf_t *text, bool *first, uint64_t pieces, int64_t cents, const char *label) {
    if (!*first) ledgertool_put(text, " + ");
    *first = false;
    if (label != NULL) {
        ledgertool_put(text, label);
        ledgertool_put_cents(text, cents);
        return;
    }
    ledgertool_put_u64(text, pieces);
    ledgertool_put(text, "x");
    ledgertool_put_u64(text, (uint64_t)cents / LEDGERTOOL_CENTS_PER_EURO);
}

void ledgertool_put_pieces(core_buf_t *text, const ledger_count_t *count) {
    bool first = true;
    size_t at;
    for (at = 0; at < LEDGER_DENOMINATIONS; at++) {
        if (count->pieces[at] != 0) put_piece(text, &first, count->pieces[at], ledger_denomination_cents[at], NULL);
    }
    if (count->coins_cents > 0 || first) put_piece(text, &first, 0, count->coins_cents, "coins ");
}

static void put_counted(core_buf_t *text, const ledger_count_t *count, const ledger_count_view_t *view) {
    ledgertool_put(text, "counted ");
    ledgertool_put_cents(text, count->counted_cents);
    if ((count->flags & LEDGER_COUNT_HAS_PIECES) != 0) {
        ledgertool_put(text, " = ");
        ledgertool_put_pieces(text, count);
    }
    ledgertool_put(text, " | book ");
    ledgertool_put_cents(text, view->book_cents);
    ledgertool_put(text, " | difference ");
    ledgertool_put_signed_cents(text, view->difference_cents);
    ledgertool_put(text, " (");
    ledgertool_put_verdict(text, view->difference_cents);
    ledgertool_put(text, ")");
}

static void put_count_recorded(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_t *count) {
    ledgertool_put(text, " | ");
    if ((count->flags & LEDGER_COUNT_IMPORTED) != 0) {
        put_imported_row(text, count->night, count->import_key);
        return;
    }
    ledgertool_put(text, "by ");
    ledgertool_put_person(text, ctx, count->recorded_by);
    ledgertool_put(text, " ");
    ledgertool_put_local_time(text, count->counted_utc);
}

static void put_count_extras(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_t *count,
                             const ledger_count_view_t *view) {
    const ledger_record_t *correction = ledger_entry(ctx->ledger, count->correction_entry);
    if ((count->flags & LEDGER_COUNT_PROVISIONAL) != 0) ledgertool_put(text, " | provisional");
    if (count->book_cents != view->book_cents) {
        ledgertool_put(text, " | the book said ");
        ledgertool_put_cents(text, count->book_cents);
        ledgertool_put(text, " when counted");
    }
    if (correction == NULL) return;
    put_reference(text, " | difference booked as entry ", count->correction_entry);
    if ((correction->flags & LEDGER_FLAG_VOIDED) != 0) ledgertool_put(text, " (voided)");
}

void ledgertool_put_count_line(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_view_t *view) {
    const ledger_count_t *count = ledger_count(ctx->ledger, view->count);
    if (count == NULL) return;
    put_head(text, count->night, " count ", view->count);
    put_counted(text, count, view);
    put_count_recorded(text, ctx, count);
    put_count_extras(text, ctx, count, view);
    put_note(text, count->note_len, ledger_count_note_complete(ctx->texts, view->count),
             ledger_count_note(ctx->texts, view->count));
}
