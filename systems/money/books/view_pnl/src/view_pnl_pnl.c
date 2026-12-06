#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/src/view_pnl_glue.h"

typedef struct view_pnl_page {
    rows *builder;
    const view_pnl_figures *figures;
    uint8_t view;
} view_pnl_page;

static const char *const view_pnl_undocumented_labels[VIEW_PNL_UNDOCUMENTED_KINDS] = {
    "Undocumented: shift pay", "Undocumented: purchases", "Undocumented: other"};
static const uint8_t view_pnl_note_registers[VIEW_PNL_REGISTERS] = {BOOKS_REGISTER_BAR, BOOKS_REGISTER_DOOR,
                                                                    BOOKS_REGISTER_OTHER};
static const char *const view_pnl_register_words[VIEW_PNL_REGISTERS] = {"door", "bar", "other"};
static const char *const view_pnl_source_words[] = {"fiscal reports", "Z sums", "printed reports",
                                                    "receipts, a report missing"};

monthcheck_inputs view_pnl_check_inputs(const view_pnl_inputs *reads) {
    return (monthcheck_inputs){.bank = reads->book, .months = reads->months, .recon = reads->matches,
                               .fiscal = reads->fiscal, .ledger = reads->ledger, .invoices = reads->invoices,
                               .sales = reads->sales, .venue = reads->venue};
}

static void view_pnl_put_figures(const view_pnl_page *page, int64_t accounting, int64_t real, bool in_accounting) {
    if (page->view != BOOKS_VIEW_REAL) view_pnl_put_figure(page->builder, accounting, in_accounting);
    if (page->view != BOOKS_VIEW_ACCOUNTING) view_pnl_put_figure(page->builder, real, true);
}

static void view_pnl_put_value(const view_pnl_page *page, int64_t cents) {
    rows_pad_to(page->builder, VIEW_PNL_LABEL_COLUMN);
    view_pnl_put_figures(page, cents, cents, true);
}

static void view_pnl_put_row(const view_pnl_page *page, const char *label, int64_t cents, bool always) {
    if (cents == 0 && !always) return;
    rows_literal(page->builder, label);
    view_pnl_put_value(page, cents);
    rows_literal(page->builder, "\n");
}

static void view_pnl_put_sources(rows *builder, uint8_t from) {
    const char *separator = "";
    for (size_t bit = 0; bit < sizeof view_pnl_source_words / sizeof view_pnl_source_words[0]; bit++) {
        if ((from & (1u << bit)) == 0) continue;
        rows_literal(builder, separator);
        rows_literal(builder, view_pnl_source_words[bit]);
        separator = " and ";
    }
}

static void view_pnl_put_sales_row(const view_pnl_page *page) {
    const char *separator = "   (";
    rows_literal(page->builder, "Sales net of VAT");
    view_pnl_put_value(page, page->figures->sales);
    for (size_t place = 0; place < VIEW_PNL_REGISTERS; place++) {
        uint8_t from = page->figures->sales_from[view_pnl_note_registers[place] - 1u];
        if (from == 0u) continue;
        rows_literal(page->builder, separator);
        rows_literal(page->builder, view_pnl_register_words[view_pnl_note_registers[place] - 1u]);
        rows_literal(page->builder, ": ");
        view_pnl_put_sources(page->builder, from);
        separator = "; ";
    }
    rows_literal(page->builder, separator[0] == ';' ? ")\n" : "\n");
}

static void view_pnl_put_tips_row(const view_pnl_page *page) {
    if (page->figures->tips == 0) return;
    rows_literal(page->builder, "Tips collected (group A)");
    view_pnl_put_value(page, page->figures->tips);
    rows_literal(page->builder, "   (passed to staff; not in the result)\n");
}

static void view_pnl_put_purchase_rows(const view_pnl_page *page) {
    static const words_noun eiks = {"EIK", "EIKs"};
    for (uint8_t class_kind = BOOKS_CLASS_STOCK; class_kind <= BOOKS_CLASS_OTHER; class_kind++) {
        if (class_kind == BOOKS_CLASS_FEES || page->figures->purchases[class_kind] == 0) continue;
        rows_literal(page->builder, "Purchases: ");
        rows_text(page->builder, VIEW_PNL_KEY_NAME, monthend_class_name(class_kind));
        view_pnl_put_value(page, page->figures->purchases[class_kind]);
        rows_literal(page->builder, "\n");
    }
    if (page->figures->purchases[BOOKS_CLASS_NONE] == 0) return;
    rows_literal(page->builder, "Purchases: unclassified (");
    words_put_count(page->builder, VIEW_PNL_KEY_NUMBER, page->figures->unclassified_eiks, &eiks);
    rows_literal(page->builder, ")");
    view_pnl_put_value(page, page->figures->purchases[BOOKS_CLASS_NONE]);
    rows_literal(page->builder, "\n");
}

static int64_t view_pnl_put_undocumented(const view_pnl_page *page, int64_t result) {
    int64_t real = result;
    for (size_t kind = 0; kind < VIEW_PNL_UNDOCUMENTED_KINDS; kind++) {
        int64_t held = page->figures->undocumented[kind];
        real = view_pnl_sum(real, held);
        if (page->view == BOOKS_VIEW_ACCOUNTING || held == 0) continue;
        rows_literal(page->builder, view_pnl_undocumented_labels[kind]);
        rows_pad_to(page->builder, VIEW_PNL_LABEL_COLUMN);
        view_pnl_put_figures(page, 0, held, false);
        rows_literal(page->builder, "\n");
    }
    return real;
}

static void view_pnl_put_rows(const view_pnl_page *page) {
    int64_t result = view_pnl_result(page->figures);
    int64_t real;
    view_pnl_put_sales_row(page);
    view_pnl_put_tips_row(page);
    view_pnl_put_purchase_rows(page);
    view_pnl_put_row(page, "Fees", page->figures->fees, false);
    view_pnl_put_row(page, "Salaries", page->figures->salaries, false);
    view_pnl_put_row(page, "Contributions", page->figures->contributions, false);
    view_pnl_put_row(page, "Other taxes", page->figures->other_taxes, false);
    real = view_pnl_put_undocumented(page, result);
    rows_literal(page->builder, "Result");
    rows_pad_to(page->builder, VIEW_PNL_LABEL_COLUMN);
    view_pnl_put_figures(page, result, real, true);
    rows_literal(page->builder, "\n");
}

static bool view_pnl_changed(const view_pnl_inputs *reads, int32_t month) {
    monthcheck_inputs inputs = view_pnl_check_inputs(reads);
    monthcheck_list list;
    return monthcheck_check(&inputs, month, 0, &list) && list.changed != 0u;
}

static void view_pnl_put_first_line(rows *builder, const view_pnl_inputs *reads, int32_t month) {
    const monthend_month_row *row = monthend_month_of(reads->months, month);
    rows_literal(builder, "Profit and loss ");
    words_put_month(builder, VIEW_PNL_KEY_DATE, month);
    if (!monthend_month_closed(reads->months, month) || row == NULL) {
        rows_literal(builder, " (open; figures can still change).\n");
        return;
    }
    rows_literal(builder, " (closed on ");
    words_put_date(builder, VIEW_PNL_KEY_DATE, eutime_local_day(row->closed_utc, VIEW_PNL_UTC_OFFSET_S));
    if (view_pnl_changed(reads, month)) rows_literal(builder, "; figures changed since");
    rows_literal(builder, ").\n");
}

void view_pnl_fill_pnl(rows *builder, const void *subject) {
    const view_pnl_subject *held = subject;
    view_pnl_page page = {.builder = builder, .figures = &held->figures, .view = held->answered->view};
    rows_begin(builder, VIEW_PNL_SHAPE_LINE);
    view_pnl_put_first_line(builder, &held->reads, held->answered->month_day);
    if (page.view == BOOKS_VIEW_BOTH) rows_literal(builder, "                                   accounting      real\n");
    view_pnl_put_rows(&page);
    view_pnl_put_notes(builder, held);
}
