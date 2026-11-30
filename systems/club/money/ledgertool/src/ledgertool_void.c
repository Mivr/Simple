#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const char *const void_names[] = {"entry_id", "reason", "before_count"};

static bool read_reason(const json_value_t *args, ledger_void_t *request, core_buf_t *text) {
    core_str_t reason;
    ledgertool_arg_t got = ledgertool_arg_text(args, "reason", 1, LEDGER_REASON_MAX, &reason);
    if (got == LEDGERTOOL_ARG_BAD) {
        return ledgertool_fail(text, "reason: give 1 to 52 bytes of text without line breaks (about 26 Cyrillic or "
                                     "52 Latin letters).");
    }
    if (!ledgertool_required(got, "reason", text)) return false;
    memcpy(request->reason, reason.ptr, reason.len);
    request->reason_len = (uint8_t)reason.len;
    return true;
}

static bool void_args(const ledgertool_ctx_t *ctx, const json_value_t *args, ledger_void_t *request,
                      bool *before_count, core_buf_t *text) {
    memset(request, 0, sizeof *request);
    *before_count = false;
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, void_names, sizeof void_names / sizeof void_names[0], text)) return false;
    if (!ledgertool_required(ledgertool_arg_entry_id(ctx, args, "entry_id", &request->entry, text), "entry_id", text)) {
        return false;
    }
    if (!read_reason(args, request, text)) return false;
    if (ledgertool_arg_bool(args, "before_count", before_count, text) == LEDGERTOOL_ARG_BAD) return false;
    request->voided_by = ctx->env.call->person;
    request->voided_utc = ledgertool_now(ctx);
    request->flags = *before_count ? LEDGER_FLAG_BEFORE_COUNT : 0;
    return true;
}

static void put_already_voided(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t entry) {
    const ledger_void_record_t *voided = ledger_void(ctx->ledger, entry);
    ledgertool_put(text, "Refused: entry ");
    ledgertool_put_u64(text, entry);
    ledgertool_put(text, " is already voided (by ");
    if (voided != NULL) {
        ledgertool_put_person(text, ctx, voided->voided_by);
        ledgertool_put(text, " ");
        ledgertool_put_local_time(text, voided->voided_utc);
    }
    ledgertool_put(text, ": ");
    ledgertool_put_str(text, ledger_void_reason(ctx->ledger, ctx->texts, entry));
    ledgertool_put_line(text, "); nothing changed.");
}

static void put_lies_before(core_buf_t *text, ledgertool_ctx_t *ctx, uint32_t entry) {
    uint32_t count = ledgertool_count_after_entry(ctx, entry);
    const ledger_count_t *recorded = ledger_count(ctx->ledger, count);
    ledgertool_put(text, "Refused: entry ");
    ledgertool_put_u64(text, entry);
    ledgertool_put(text, " lies before count ");
    ledgertool_put_u64(text, count);
    ledgertool_put(text, " of ");
    if (recorded != NULL) ledgertool_put_date(text, recorded->night);
    ledgertool_put_line(text, "; voiding it changes that count's difference. Give before_count true if that is "
                              "intended. Nothing changed.");
}

static void put_refusal(core_buf_t *text, ledgertool_ctx_t *ctx, uint32_t entry, uint8_t reason) {
    if (reason == LEDGER_REJECT_ALREADY_VOIDED) {
        put_already_voided(text, ctx, entry);
    } else if (reason == LEDGER_REJECT_BEFORE_COUNT) {
        put_lies_before(text, ctx, entry);
    } else if (reason == LEDGER_REJECT_FULL) {
        ledgertool_put(text, "Refused: the list of voided entries is full (");
        ledgertool_put_u64(text, LEDGER_VOIDS_CAP);
        ledgertool_put_line(text, "); nothing changed.");
    } else if (reason == LEDGER_REJECT_TEXTS_FULL) {
        ledgertool_put_texts_full(text, "give a shorter reason.");
    } else {
        ledgertool_put(text, "Refused: the void is not valid (reason ");
        ledgertool_put_u64(text, reason);
        ledgertool_put_line(text, "); nothing changed.");
    }
}

static bool is_till_booking(const ledger_record_t *record) {
    return record != NULL && record->kind == LEDGER_KIND_INCOME && record->till == LEDGER_TILL_BOTH;
}

static void put_enter_again(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t entry) {
    const ledger_record_t *record = ledger_entry(ctx->ledger, entry);
    if (is_till_booking(record)) {
        ledgertool_put(text, "To book the till cash of that night again, call book_till_cash with date ");
        ledgertool_put_date(text, record->night);
        ledgertool_put_line(text, ".");
        return;
    }
    ledgertool_put(text, "To enter it again with the right values, call add_cash_entry with replaces_entry_id ");
    ledgertool_put_u64(text, entry);
    ledgertool_put_line(text, ".");
}

static void put_voided(core_buf_t *text, ledgertool_ctx_t *ctx, uint32_t entry, const ledgertool_watch_t *watch) {
    ledger_view_t view;
    ledgertool_put(text, "Voided entry ");
    ledgertool_put_u64(text, entry);
    ledgertool_put_line(text, ".");
    if (ledgertool_entry_view(ctx, entry, &view)) ledgertool_put_entry_line(text, ctx, &view);
    ledgertool_put_changed_counts(text, ctx, watch);
    ledgertool_put_balance_now(text, ctx);
    put_enter_again(text, ctx, entry);
    ledgertool_put_nearly_full(text, ctx);
}

static bool answer(core_buf_t *text, ledgertool_ctx_t *ctx, const ledger_void_t *request, bool before_count) {
    ledgertool_result_t result;
    ledgertool_watch_t watch;
    ledgertool_watch_start(ctx, ledger_entry(ctx->ledger, request->entry)->night, before_count, &watch);
    result = ledgertool_submit(ctx, LEDGER_VOID_ENTRY, request, sizeof *request, LEDGER_ENTRY_VOIDED);
    if (result.outcome == LEDGERTOOL_NOT_RECORDED) {
        ledgertool_put_line(text, "Not voided: the change could not be recorded.");
        return true;
    }
    if (result.outcome == LEDGERTOOL_REFUSED) {
        put_refusal(text, ctx, request->entry, result.reason);
        return true;
    }
    put_voided(text, ctx, request->entry, &watch);
    return false;
}

bool ledgertool_void_cash_entry(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    ledger_void_t request;
    bool before_count = false;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (void_args(bound, args, &request, &before_count, text)) {
        *is_error = answer(text, bound, &request, before_count);
    }
    return !core_buf_overflow(text);
}
