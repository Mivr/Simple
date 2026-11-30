#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const char *const list_names[] = {"from_date", "to_date", "kind", "category", "direction", "offset"};
static const ledgertool_noun_t lines_noun = {"line", "lines"};

typedef struct {
    int32_t from_night, to_night;
    uint8_t kind, category, direction;
    uint32_t offset;
} list_query_t;

static bool list_args(const ledgertool_ctx_t *ctx, const json_value_t *args, list_query_t *query, core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!ledgertool_args_object(args, text)) return false;
    if (!ledgertool_args_known(args, list_names, sizeof list_names / sizeof list_names[0], text)) return false;
    if (!ledgertool_range(ctx, args, LEDGERTOOL_LISTING_DEFAULT_SPAN, &query->from_night, &query->to_night, text)) {
        return false;
    }
    if (ledgertool_arg_kind(args, &query->kind, text) == LEDGERTOOL_ARG_BAD) return false;
    if (ledgertool_arg_category(args, &query->category, text) == LEDGERTOOL_ARG_BAD) return false;
    if (ledgertool_arg_direction(args, &query->direction, text) == LEDGERTOOL_ARG_BAD) return false;
    return ledgertool_arg_offset(args, LEDGER_LINES_CAP, &query->offset, text) != LEDGERTOOL_ARG_BAD;
}

static bool filtered(const list_query_t *query) {
    return query->kind != 0 || query->category != 0 || query->direction != 0;
}

static ledger_filter_t filter_of(const list_query_t *query) {
    ledger_filter_t filter;
    memset(&filter, 0, sizeof filter);
    filter.from_night = query->from_night;
    filter.to_night = query->to_night;
    if (query->kind != 0) filter.kinds = (uint16_t)(1u << query->kind);
    if (query->category != 0) filter.categories = (uint16_t)(1u << query->category);
    if (query->direction != 0) filter.directions = (uint8_t)(1u << query->direction);
    filter.with_counts = filtered(query) ? 0 : 1;
    return filter;
}

static void put_part(core_buf_t *text, bool *first, const char *label, core_str_t value) {
    if (value.len == 0) return;
    ledgertool_put(text, *first ? ", entries only (" : ", ");
    *first = false;
    ledgertool_put(text, label);
    ledgertool_put_str(text, value);
}

static void put_range(core_buf_t *text, const list_query_t *query) {
    bool first = true;
    ledgertool_put(text, " in the cash ledger from ");
    ledgertool_put_date(text, query->from_night);
    ledgertool_put(text, " to ");
    ledgertool_put_date(text, query->to_night);
    put_part(text, &first, "kind ", ledger_kind_name(query->kind));
    put_part(text, &first, "category ", ledger_category_name(query->category));
    if (query->direction != 0) {
        put_part(text, &first, "direction ", core_str_from_cstr(query->direction == LEDGER_IN ? "in" : "out"));
    }
    if (!first) ledgertool_put(text, ")");
}

static void put_closing(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t to_night) {
    ledgertool_put(text, "Book balance after ");
    ledgertool_put_date(text, to_night);
    ledgertool_put(text, ": ");
    ledgertool_put_cents(text, ledger_balance_after(ctx->ledger, to_night));
    ledgertool_put_line(text, ".");
}

static size_t closing_bytes(core_buf_t *text, const ledgertool_ctx_t *ctx, int32_t to_night) {
    size_t mark = core_buf_len(text), bytes;
    put_closing(text, ctx, to_night);
    bytes = core_buf_len(text) - mark;
    core_buf_truncate(text, mark);
    return bytes;
}

static void put_view(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_view_t *view) {
    ledger_count_view_t count;
    if (view->entry != 0) {
        ledgertool_put_entry_line(text, ctx, view);
        return;
    }
    if (!ledger_count_view(ctx->ledger, view->count, &count)) return;
    ledgertool_put_count_line(text, ctx, &count);
    ledgertool_put(text, "\n");
}

static bool put_page(core_buf_t *text, const ledgertool_ctx_t *ctx, size_t got, size_t limit, size_t *shown) {
    size_t at;
    for (at = 0; at < got; at++) {
        size_t mark = core_buf_len(text);
        put_view(text, ctx, &ctx->views[at]);
        if (core_buf_len(text) > limit) {
            core_buf_truncate(text, mark);
            return false;
        }
        (*shown)++;
    }
    return true;
}

static size_t put_lines(core_buf_t *text, ledgertool_ctx_t *ctx, const ledger_filter_t *filter, size_t offset,
                        size_t limit) {
    size_t shown = 0, matched = 0, got;
    do {
        got = ledger_lines(ctx->ledger, filter, offset + shown, ctx->views, LEDGERTOOL_PAGE_LINES, &matched);
        if (!put_page(text, ctx, got, limit, &shown)) break;
    } while (got > 0);
    return shown;
}

static void put_header(core_buf_t *text, const ledgertool_ctx_t *ctx, const list_query_t *query, size_t matched) {
    ledgertool_put_count(text, matched, "line", "lines");
    put_range(text, query);
    ledgertool_put(text, ". Amounts in EUR. Book balance before ");
    ledgertool_put_date(text, query->from_night);
    ledgertool_put(text, ": ");
    ledgertool_put_cents(text, ledger_balance_after(ctx->ledger, query->from_night - 1));
    ledgertool_put_line(text, ".");
}

static void put_empty(core_buf_t *text, const ledgertool_ctx_t *ctx, const list_query_t *query) {
    ledgertool_put(text, "No lines");
    put_range(text, query);
    ledgertool_put(text, ". Book balance after ");
    ledgertool_put_date(text, query->to_night);
    ledgertool_put(text, ": ");
    ledgertool_put_cents(text, ledger_balance_after(ctx->ledger, query->to_night));
    ledgertool_put_line(text, " EUR.");
}

static void write_list(core_buf_t *text, ledgertool_ctx_t *ctx, const list_query_t *query) {
    ledger_filter_t filter = filter_of(query);
    size_t start = core_buf_len(text), matched = 0, shown, limit;
    ledger_lines(ctx->ledger, &filter, 0, ctx->views, 1, &matched);
    if (matched == 0) {
        put_empty(text, ctx, query);
        return;
    }
    put_header(text, ctx, query, matched);
    limit = start + LEDGERTOOL_TEXT_BUDGET - LEDGERTOOL_NOT_SHOWN_RESERVE - closing_bytes(text, ctx, query->to_night);
    shown = query->offset < matched ? put_lines(text, ctx, &filter, query->offset, limit) : 0;
    if (query->offset + shown < matched) {
        ledgertool_put_not_shown(text, matched - query->offset - shown, query->offset + shown, lines_noun);
    }
    put_closing(text, ctx, query->to_night);
}

bool ledgertool_list_cash_ledger(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    ledgertool_ctx_t *bound = ledgertool_bound(ctx);
    list_query_t query;
    if (text == NULL || is_error == NULL) return false;
    *is_error = true;
    if (bound == NULL) {
        ledgertool_put_line(text, "the cash ledger is not available.");
    } else if (list_args(bound, args, &query, text)) {
        write_list(text, bound, &query);
        *is_error = false;
    }
    return !core_buf_overflow(text);
}
