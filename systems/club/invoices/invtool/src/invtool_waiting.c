#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    bool include_unreadable;
    uint32_t offset;
} waiting_query_t;

static const char *const waiting_names[] = {"include_unreadable", "offset"};
static const invtool_noun_t file_noun = {"file", "files"};

static bool waiting_args(const json_value_t *args, waiting_query_t *query, core_buf_t *text) {
    const json_value_t *flag = invtool_arg(args, "include_unreadable");
    query->include_unreadable = false;
    query->offset = 0;
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, waiting_names, sizeof waiting_names / sizeof waiting_names[0], text)) return false;
    if (flag != NULL && !json_get_bool(flag, &query->include_unreadable)) {
        return invtool_fail(text, "include_unreadable: give true or false.");
    }
    return invtool_arg_offset(args, &query->offset, text) != INVTOOL_ARG_BAD;
}

static void put_header(core_buf_t *text, const waiting_query_t *query, size_t matched) {
    if (matched == 0) {
        invtool_put_line(text, "No files waiting to be read.");
        return;
    }
    invtool_put_count(text, matched, file_noun);
    invtool_put(text, " waiting to be read");
    invtool_put_line(text, query->include_unreadable ? " or read again." : ".");
}

static void write_waiting(core_buf_t *text, invtool_ctx_t *ctx, const waiting_query_t *query) {
    size_t start = core_buf_len(text), matched = 0, got, shown, limit;
    got = invoices_waiting(ctx->invoices, query->include_unreadable, query->offset, ctx->ids, INVOICES_CAP, &matched);
    put_header(text, query, matched);
    limit = start + INVTOOL_TEXT_BUDGET - INVTOOL_NOT_SHOWN_RESERVE - invtool_warning_bytes(text, ctx);
    shown = invtool_put_page(text, ctx, ctx->ids, got, limit);
    if (query->offset + shown < matched) {
        invtool_put_not_shown(text, matched - query->offset - shown, query->offset + shown, file_noun);
    }
    invtool_put_warning(text, ctx);
}

bool invtool_list_invoice_files_to_read(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    waiting_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!waiting_args(args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    write_waiting(text, bound, &query);
    return invtool_finish(text, is_error, true);
}
