#include <string.h>

#include "systems/club/invoices/invtool/src/invtool_internal.h"

typedef struct {
    invoices_filter_t filter;
    uint32_t offset;
} list_query_t;

typedef struct {
    const char *word;
    uint8_t status;
    invtool_noun_t noun;
} status_row_t;

static const char *const list_names[] = {"status", "from_date", "to_date", "supplier", "offset"};
static const status_row_t status_rows[] = {
    {"unpaid", INVOICES_LIST_UNPAID, {"unpaid invoice", "unpaid invoices"}},
    {"paid", INVOICES_LIST_PAID, {"paid invoice", "paid invoices"}},
    {"all", INVOICES_LIST_ALL, {"file", "files"}},
    {"problems", INVOICES_LIST_PROBLEMS, {"invoice with problems", "invoices with problems"}},
};
static const invtool_noun_t invoice_noun = {"invoice", "invoices"};
static const invtool_noun_t file_noun = {"file", "files"};

static const status_row_t *row_of(uint8_t status) {
    size_t position;
    for (position = 0; position < sizeof status_rows / sizeof status_rows[0]; position++) {
        if (status_rows[position].status == status) return &status_rows[position];
    }
    return &status_rows[0];
}

static bool status_arg(const json_value_t *args, uint8_t *status, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "status");
    core_str_t word;
    size_t position;
    *status = INVOICES_LIST_UNPAID;
    if (given == NULL) return true;
    if (!json_get_str(given, &word)) return invtool_fail(text, "status: give unpaid, paid, all or problems.");
    for (position = 0; position < sizeof status_rows / sizeof status_rows[0]; position++) {
        if (!core_str_eq(word, core_str_from_cstr(status_rows[position].word))) continue;
        *status = status_rows[position].status;
        return true;
    }
    return invtool_fail(text, "status: give unpaid, paid, all or problems.");
}

static bool date_arg(const json_value_t *args, const char *name, int32_t *day, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, name);
    *day = 0;
    if (given == NULL || invtool_day_of(given, false, day)) return true;
    return invtool_bad_date(text, core_str_from_cstr(name));
}

static bool supplier_arg(const json_value_t *args, core_str_t *supplier, core_buf_t *text) {
    const json_value_t *given = invtool_arg(args, "supplier");
    *supplier = (core_str_t){NULL, 0};
    if (given == NULL) return true;
    if (json_get_str(given, supplier) && supplier->len > 0 && supplier->len <= INVOICES_SUPPLIER_MAX &&
        invtool_text_ok(*supplier)) {
        return true;
    }
    return invtool_fail(text, "supplier: give 1 to 120 bytes: the EIK, or part of the name.");
}

static bool list_args(const json_value_t *args, list_query_t *query, core_buf_t *text) {
    memset(query, 0, sizeof *query);
    if (!invtool_args_object(args, text)) return false;
    if (!invtool_args_known(args, list_names, sizeof list_names / sizeof list_names[0], text)) return false;
    if (!status_arg(args, &query->filter.status, text)) return false;
    if (!date_arg(args, "from_date", &query->filter.from_day, text)) return false;
    if (!date_arg(args, "to_date", &query->filter.to_day, text)) return false;
    if (query->filter.from_day != 0 && query->filter.to_day != 0 && query->filter.to_day < query->filter.from_day) {
        return invtool_fail(text, "to_date: must not be before from_date.");
    }
    if (!supplier_arg(args, &query->filter.supplier, text)) return false;
    return invtool_arg_offset(args, &query->offset, text) != INVTOOL_ARG_BAD;
}

static void put_header(core_buf_t *text, const list_query_t *query, size_t matched) {
    const status_row_t *row = row_of(query->filter.status);
    if (matched == 0) {
        invtool_put(text, "No ");
        invtool_put(text, row->noun.many);
    } else {
        invtool_put_count(text, matched, row->noun);
    }
    if (query->filter.from_day != 0) {
        invtool_put(text, " from ");
        invtool_put_date(text, query->filter.from_day);
    }
    if (query->filter.to_day != 0) {
        invtool_put(text, " to ");
        invtool_put_date(text, query->filter.to_day);
    }
    if (query->filter.supplier.len > 0) {
        invtool_put(text, " of supplier \"");
        invtool_put_str(text, query->filter.supplier);
        core_buf_put_char(text, '"');
    }
    invtool_put_line(text, ".");
}

static size_t totals_reserve(core_buf_t *text, const invtool_ctx_t *ctx, const invtool_totals_t *totals) {
    size_t mark = core_buf_len(text), bytes;
    if (totals->status != INVOICES_LIST_UNPAID && totals->status != INVOICES_LIST_PAID) return 0;
    invtool_put_totals(text, ctx, totals);
    bytes = invtool_measure_end(text, mark);
    return bytes > INVTOOL_TOTALS_RESERVE ? bytes : INVTOOL_TOTALS_RESERVE;
}

static void write_list(core_buf_t *text, invtool_ctx_t *ctx, const list_query_t *query) {
    size_t start = core_buf_len(text), matched = 0, got, shown = 0, limit;
    invtool_totals_t totals;
    got = invoices_list(ctx->invoices, ctx->texts, ctx->ledger, &ctx->requests, &query->filter, 0, ctx->ids,
                        INVOICES_CAP, &matched);
    put_header(text, query, matched);
    totals = invtool_totals_count(ctx, got == 0 ? 0 : query->filter.status, got);
    limit = start + INVTOOL_TEXT_BUDGET - INVTOOL_NOT_SHOWN_RESERVE - totals_reserve(text, ctx, &totals) -
            invtool_warning_bytes(text, ctx);
    if (query->offset < got) shown = invtool_put_page(text, ctx, ctx->ids + query->offset, got - query->offset, limit);
    if (query->offset + shown < matched) {
        invtool_put_not_shown(text, matched - query->offset - shown, query->offset + shown,
                              query->filter.status == INVOICES_LIST_ALL ? file_noun : invoice_noun);
    }
    invtool_put_totals(text, ctx, &totals);
    invtool_put_warning(text, ctx);
}

bool invtool_list_invoices(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error) {
    invtool_ctx_t *bound = invtool_bound(ctx);
    list_query_t query;
    if (text == NULL || is_error == NULL) return false;
    if (!list_args(args, &query, text)) return invtool_finish(text, is_error, false);
    if (bound == NULL) return invtool_finish(text, is_error, invtool_not_available(text));
    write_list(text, bound, &query);
    return invtool_finish(text, is_error, true);
}
