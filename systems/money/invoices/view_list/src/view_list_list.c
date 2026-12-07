#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

typedef struct view_list_status_row {
    uint8_t status;
    const char *one;
    const char *many;
} view_list_status_row;

static const view_list_status_row view_list_status_rows[] = {
    {INVOICES_LIST_UNPAID, "unpaid invoice", "unpaid invoices"},
    {INVOICES_LIST_PAID, "paid invoice", "paid invoices"},
    {INVOICES_LIST_ALL, "file", "files"},
    {INVOICES_LIST_PROBLEMS, "invoice with problems", "invoices with problems"},
};

static const view_list_status_row *view_list_row_of(uint8_t status) {
    for (size_t position = 0; position < sizeof view_list_status_rows / sizeof view_list_status_rows[0]; position++) {
        if (view_list_status_rows[position].status == status) return &view_list_status_rows[position];
    }
    return &view_list_status_rows[0];
}

static void view_list_put_filter(rows *builder, const view_list_filter *filter) {
    if (filter->from_day != 0) {
        rows_literal(builder, " from ");
        invoices_lines_put_date(builder, filter->from_day);
    }
    if (filter->to_day != 0) {
        rows_literal(builder, " to ");
        invoices_lines_put_date(builder, filter->to_day);
    }
    if (filter->supplier.len > 0) {
        rows_literal(builder, " of supplier \"");
        invoices_lines_put_user(builder, filter->supplier);
        rows_literal(builder, "\"");
    }
    rows_literal(builder, ".\n");
}

static void view_list_put_header(rows *builder, const view_list_filter *filter, uint32_t matched) {
    const view_list_status_row *row = view_list_row_of(filter->status);
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (matched == 0) {
        rows_literal(builder, "No ");
        rows_literal(builder, row->many);
    } else {
        invoices_lines_put_count(builder, matched, row->one, row->many);
    }
    view_list_put_filter(builder, filter);
}

static uint32_t view_list_totals_reserve(rows *builder, const view_list_subject *subject, const view_list_totals *totals) {
    rows mark = *builder;
    uint32_t before = rows_shown(builder);
    uint32_t bytes;
    if (totals->status != INVOICES_LIST_UNPAID && totals->status != INVOICES_LIST_PAID) return 0;
    view_list_put_totals(builder, subject, totals);
    bytes = rows_shown(builder) - before;
    rows_restore(builder, &mark);
    return bytes > VIEW_LIST_TOTALS_RESERVE ? bytes : VIEW_LIST_TOTALS_RESERVE;
}

static uint32_t view_list_put_page(rows *builder, const view_list_subject *subject, const view_list_filter *filter, int64_t limit) {
    uint32_t count = money_invoices_count(subject->world.invoices);
    uint32_t index = 0;
    uint32_t shown = 0;
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        rows mark = *builder;
        if (!view_list_matches(subject, filter, invoice)) continue;
        if (index++ < subject->answered->offset) continue;
        invoices_lines_put_invoice_line(builder, &subject->world, invoice);
        if ((int64_t)rows_shown(builder) > limit) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

static void view_list_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset, uint8_t status) {
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (status == INVOICES_LIST_ALL) {
        invoices_lines_put_count(builder, not_shown, "more file", "more files");
    } else {
        invoices_lines_put_count(builder, not_shown, "more invoice", "more invoices");
    }
    rows_literal(builder, " not shown; call again with offset ");
    invoices_lines_put_number(builder, next_offset);
    rows_literal(builder, " to see them.\n");
}

void view_list_fill_list(rows *builder, const void *subject) {
    const view_list_subject *view_subject = subject;
    view_list_filter filter = view_list_filter_of(view_subject);
    view_list_totals totals = view_list_gather(view_subject, &filter);
    uint64_t offset = view_subject->answered->offset;
    int64_t limit;
    uint64_t shown = 0;
    view_list_put_header(builder, &filter, totals.matched);
    limit = (int64_t)VIEW_LIST_TEXT_BUDGET - VIEW_LIST_NOT_SHOWN_RESERVE - view_list_totals_reserve(builder, view_subject, &totals) -
            invoices_lines_warning_bytes(builder, &view_subject->world);
    if (offset < totals.matched) shown = view_list_put_page(builder, view_subject, &filter, limit);
    if (offset + shown < totals.matched) view_list_put_not_shown(builder, totals.matched - offset - shown, offset + shown, filter.status);
    view_list_put_totals(builder, view_subject, &totals);
    invoices_lines_put_warning(builder, &view_subject->world);
}
