#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

bool ledgertool_book(ledgertool_ctx_t *ctx, const ledger_entry_t *entry, core_str_t note, bool before_count,
                     ledgertool_result_t *result, ledgertool_watch_t *watch) {
    ledgertool_watch_start(ctx, entry->night, before_count, watch);
    *result = ledgertool_submit(ctx, LEDGER_ADD_ENTRY, entry, sizeof *entry, LEDGER_ENTRY_ADDED);
    if (result->outcome != LEDGERTOOL_STORED) return true;
    return ledgertool_send_note(ctx, result->id, LEDGER_TEXT_ENTRY_NOTE, note);
}

static void put_before_count(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t night) {
    uint32_t count = ledgertool_first_count_after(ctx, night);
    const ledger_count_t *recorded = ledger_count(ctx->ledger, count);
    ledgertool_put(text, "Refused: an entry for night ");
    ledgertool_put_date(text, night);
    ledgertool_put(text, " would come before count ");
    ledgertool_put_u64(text, count);
    ledgertool_put(text, " of ");
    ledgertool_put_date(text, recorded == NULL ? night : recorded->night);
    ledgertool_put_line(text, " and change its difference; give before_count true if that is intended. Nothing "
                              "changed.");
}

static void put_replacement_refusal(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t replaces,
                                    uint8_t reason) {
    const ledger_void_record_t *voided = ledger_void(ctx->ledger, replaces);
    ledgertool_put(text, "Refused: entry ");
    ledgertool_put_u64(text, replaces);
    if (reason == LEDGER_REJECT_NOT_VOIDED) {
        ledgertool_put_line(text, " is not voided; void it first with void_cash_entry. Nothing changed.");
        return;
    }
    ledgertool_put(text, " was already replaced by entry ");
    ledgertool_put_u64(text, voided == NULL ? 0 : voided->replaced_by);
    ledgertool_put_line(text, ". Nothing changed.");
}

void ledgertool_put_entry_refusal(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_entry_t *entry,
                                  uint8_t reason) {
    if (reason == LEDGER_REJECT_BEFORE_COUNT) {
        put_before_count(text, ctx, entry->night);
    } else if (reason == LEDGER_REJECT_NOT_VOIDED || reason == LEDGER_REJECT_ALREADY_REPLACED) {
        put_replacement_refusal(text, ctx, entry->replaces, reason);
    } else if (reason == LEDGER_REJECT_NOT_EMPTY) {
        ledgertool_put_line(text, "Refused: an opening balance can only be the first line of an empty cash ledger. "
                                  "Nothing changed.");
    } else if (reason == LEDGER_REJECT_FULL) {
        ledgertool_put(text, "Refused: the cash ledger is full (");
        ledgertool_put_u64(text, LEDGER_ENTRIES_CAP);
        ledgertool_put_line(text, " entries); nothing changed.");
    } else if (reason == LEDGER_REJECT_TEXTS_FULL) {
        ledgertool_put_texts_full(text, "give a shorter note or counterparty.");
    } else {
        ledgertool_put(text, "Refused: the entry is not valid (reason ");
        ledgertool_put_u64(text, reason);
        ledgertool_put_line(text, "); nothing changed.");
    }
}

void ledgertool_put_entry_after(core_buf_t *text, ledgertool_ctx_t *ctx, uint32_t entry,
                                const ledgertool_watch_t *watch, bool note_ok) {
    ledger_view_t view;
    if (ledgertool_entry_view(ctx, entry, &view)) ledgertool_put_entry_line(text, ctx, &view);
    ledgertool_put_changed_counts(text, ctx, watch);
    ledgertool_put_note_warning(text, note_ok);
    ledgertool_put_balance_now(text, ctx);
    ledgertool_put_nearly_full(text, ctx);
}

static void put_added(core_buf_t *text, uint32_t entry, uint32_t replaces) {
    ledgertool_put(text, "Added entry ");
    ledgertool_put_u64(text, entry);
    if (replaces != 0) {
        ledgertool_put(text, "; it replaces voided entry ");
        ledgertool_put_u64(text, replaces);
    }
    ledgertool_put_line(text, ".");
}

static bool answer(core_buf_t *text, ledgertool_ctx_t *ctx, const ledger_entry_t *entry, core_str_t note,
                   bool before_count) {
    ledgertool_result_t result;
    ledgertool_watch_t watch;
    bool note_ok = ledgertool_book(ctx, entry, note, before_count, &result, &watch);
    if (result.outcome == LEDGERTOOL_NOT_RECORDED) {
        ledgertool_put_line(text, "Not added: the change could not be recorded.");
        return true;
    }
    if (result.outcome == LEDGERTOOL_REFUSED) {
        ledgertool_put_entry_refusal(text, ctx, entry, result.reason);
        return true;
    }
    put_added(text, result.id, entry->replaces);
    ledgertool_put_entry_after(text, ctx, result.id, &watch, note_ok);
    return false;
}

bool ledgertool_add_cash_entry(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    ledger_entry_t entry;
    core_str_t note;
    bool before_count = false;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (ledgertool_entry_args(bound, args, &entry, &note, &before_count, text)) {
        *is_error = answer(text, bound, &entry, note, before_count);
    }
    return !core_buf_overflow(text);
}
