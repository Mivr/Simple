#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const char *const counts_names[] = {"from_date", "to_date", "offset"};
static const ledgertool_noun_t counts_noun = {"count", "counts"};

static void put_since(core_buf_t *text, const ledger_count_view_t *view) {
    if (view->previous == 0) {
        ledgertool_put(text, " | since the start: in ");
    } else {
        ledgertool_put(text, " | since count ");
        ledgertool_put_u64(text, view->previous);
        ledgertool_put(text, ": in ");
    }
    ledgertool_put_cents(text, view->since_in_cents);
    ledgertool_put(text, ", out ");
    ledgertool_put_cents(text, view->since_out_cents);
    ledgertool_put(text, " in ");
    ledgertool_put_count(text, view->since_entries, "entry", "entries");
    if (view->since_voided > 0) {
        ledgertool_put(text, " (");
        ledgertool_put_u64(text, view->since_voided);
        ledgertool_put(text, " voided)");
    }
    ledgertool_put(text, "\n");
}

static bool put_page(core_buf_t *text, const ledgertool_ctx_t *ctx, size_t got, size_t limit, size_t *shown) {
    size_t at;
    for (at = 0; at < got; at++) {
        size_t mark = core_buf_len(text);
        ledgertool_put_count_line(text, ctx, &ctx->counts_before[at]);
        put_since(text, &ctx->counts_before[at]);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            return false;
        }
        (*shown)++;
    }
    return true;
}

static size_t put_counts(core_buf_t *text, ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night,
                         size_t offset, size_t limit) {
    size_t shown = 0, matched = 0, got;
    do {
        got = ledger_counts_between(ctx->ledger, from_night, to_night, offset + shown, ctx->counts_before,
                                    LEDGERTOOL_COUNTS_COMPARED, &matched);
        if (!put_page(text, ctx, got, limit, &shown)) break;
    } while (got > 0);
    return shown;
}

static void put_range(core_buf_t *text, int32_t from_night, int32_t to_night) {
    ledgertool_put(text, " from ");
    ledgertool_put_date(text, from_night);
    ledgertool_put(text, " to ");
    ledgertool_put_date(text, to_night);
}

static void write_counts(core_buf_t *text, ledgertool_ctx_t *ctx, int32_t from_night, int32_t to_night,
                         uint32_t offset) {
    size_t start = core_buf_len(text), matched = 0, shown;
    ledger_counts_between(ctx->ledger, from_night, to_night, 0, ctx->counts_before, 1, &matched);
    if (matched == 0) {
        ledgertool_put(text, "No counts");
        put_range(text, from_night, to_night);
        ledgertool_put_line(text, ".");
        return;
    }
    ledgertool_put_count(text, matched, "count", "counts");
    put_range(text, from_night, to_night);
    ledgertool_put_line(text, ". Amounts in EUR.");
    shown = offset < matched ? put_counts(text, ctx, from_night, to_night, offset,
                                          start + LEDGERTOOL_TEXT_BUDGET - LEDGERTOOL_NOT_SHOWN_RESERVE)
                             : 0;
    if (offset + shown < matched) ledgertool_put_not_shown(text, matched - offset - shown, offset + shown, counts_noun);
}

static bool counts_args(const ledgertool_ctx_t *ctx, const json_value_t *args, int32_t *from_night,
                        int32_t *to_night, uint32_t *offset, core_buf_t *text) {
    *offset = 0;
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, counts_names, sizeof counts_names / sizeof counts_names[0], text)) return false;
    if (!ledgertool_range(ctx, args, LEDGERTOOL_COUNTS_DEFAULT_SPAN, from_night, to_night, text)) return false;
    return ledgertool_arg_offset(args, LEDGER_COUNTS_CAP, offset, text) != LEDGERTOOL_ARG_BAD;
}

bool ledgertool_list_cash_counts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    int32_t from_night = 0, to_night = 0;
    uint32_t offset = 0;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (counts_args(bound, args, &from_night, &to_night, &offset, text)) {
        write_counts(text, bound, from_night, to_night, offset);
        *is_error = false;
    }
    return !core_buf_overflow(text);
}
