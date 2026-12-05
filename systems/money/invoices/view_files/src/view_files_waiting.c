#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/src/view_files_glue.h"

static bool view_files_waits(const view_files_subject *subject, uint32_t invoice) {
    uint8_t state = money_invoices_state_of(subject->world.invoices, invoice);
    return state == INVOICES_NEW || (subject->answered->include_unreadable != 0u && state == INVOICES_UNREADABLE);
}

static uint32_t view_files_count_waiting(const view_files_subject *subject) {
    uint32_t count = money_invoices_count(subject->world.invoices);
    uint32_t matched = 0;
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (view_files_waits(subject, invoice)) matched++;
    }
    return matched;
}

static void view_files_put_header(rows *builder, const view_files_subject *subject, uint32_t matched) {
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    if (matched == 0u) {
        rows_literal(builder, "No files waiting to be read.\n");
        return;
    }
    invoices_lines_put_count(builder, matched, "file", "files");
    rows_literal(builder, " waiting to be read");
    rows_literal(builder, subject->answered->include_unreadable != 0u ? " or read again.\n" : ".\n");
}

static uint32_t view_files_put_page(rows *builder, const view_files_subject *subject, int64_t limit) {
    uint32_t count = money_invoices_count(subject->world.invoices);
    uint32_t index = 0;
    uint32_t shown = 0;
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        rows mark = *builder;
        if (!view_files_waits(subject, invoice) || index++ < subject->answered->offset) continue;
        invoices_lines_put_invoice_line(builder, &subject->world, invoice);
        if ((int64_t)rows_shown(builder) > limit) {
            rows_restore(builder, &mark);
            break;
        }
        shown++;
    }
    return shown;
}

static void view_files_put_not_shown(rows *builder, uint64_t not_shown, uint64_t next_offset) {
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    invoices_lines_put_count(builder, not_shown, "more file", "more files");
    rows_literal(builder, " not shown; call again with offset ");
    invoices_lines_put_number(builder, next_offset);
    rows_literal(builder, " to see them.\n");
}

void view_files_fill_waiting(rows *builder, const void *subject) {
    const view_files_subject *view_subject = subject;
    uint64_t offset = view_subject->answered->offset;
    uint32_t matched = view_files_count_waiting(view_subject);
    uint64_t shown = 0;
    int64_t limit;
    view_files_put_header(builder, view_subject, matched);
    limit = (int64_t)VIEW_FILES_TEXT_BUDGET - VIEW_FILES_NOT_SHOWN_RESERVE - invoices_lines_warning_bytes(builder, &view_subject->world);
    if (offset < matched) shown = view_files_put_page(builder, view_subject, limit);
    if (offset + shown < matched) view_files_put_not_shown(builder, matched - offset - shown, offset + shown);
    invoices_lines_put_warning(builder, &view_subject->world);
}
