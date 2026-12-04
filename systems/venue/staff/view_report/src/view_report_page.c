#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/staff/view_report/src/view_report_glue.h"

_Static_assert(VIEW_REPORT_NOT_SHOWN_RESERVE < VIEW_REPORT_TEXT_BUDGET, "the reserve leaves room for lines");

bool view_report_fits(const rows *builder) {
    return rows_shown(builder) <= (uint32_t)(VIEW_REPORT_TEXT_BUDGET - VIEW_REPORT_NOT_SHOWN_RESERVE);
}

void view_report_page_start(view_report_run *run, size_t offset) {
    run->page.offset = offset;
    run->page.index = 0;
    run->page.shown = 0;
    run->page.not_shown = 0;
    run->page.mark = *run->builder;
}

void view_report_page_begin(view_report_run *run) {
    run->page.mark = *run->builder;
    rows_begin(run->builder, VIEW_REPORT_SHAPE_LINE);
}

void view_report_page_end(view_report_run *run) {
    view_report_page *page = &run->page;
    size_t index = page->index++;
    rows_literal(run->builder, "\n");
    if (index < page->offset) {
        rows_restore(run->builder, &page->mark);
        return;
    }
    if (page->not_shown > 0 || !view_report_fits(run->builder)) {
        rows_restore(run->builder, &page->mark);
        page->not_shown++;
        return;
    }
    page->shown++;
}

void view_report_page_finish(view_report_run *run) {
    if (run->page.not_shown == 0) return;
    rows_begin(run->builder, VIEW_REPORT_SHAPE_HEAD);
    rows_unsigned(run->builder, VIEW_REPORT_KEY_COUNT, run->page.not_shown);
    rows_literal(run->builder, " more not shown; call again with offset ");
    rows_unsigned(run->builder, VIEW_REPORT_KEY_COUNT, (uint64_t)run->page.offset + run->page.shown);
    rows_literal(run->builder, ".\n");
}
