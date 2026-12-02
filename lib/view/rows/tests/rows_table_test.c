#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "lib/view/rows/tests/kit.h"
#include "lib/view/rows/tests/pen.h"

enum { PNL_SHAPE_HEAD = 1, PNL_SHAPE_ROW = 2 };

enum { PNL_KEY_MONTH = 1, PNL_KEY_LABEL, PNL_KEY_ACCOUNTING, PNL_KEY_REAL, PNL_KEY_COUNT, PNL_KEY_NOTE };

enum { PNL_LABEL_COLUMN = 35, PNL_FIGURE_COLUMN = 10, PNL_CLASSES = 4, PNL_PLAIN = 4, PNL_UNDOCUMENTED = 3 };

enum { PNL_REGISTERS = 3, PNL_SOURCES = 4, PNL_FISCAL = 1, PNL_ZSUMS = 2 };

enum { PNL_VIEW_ACCOUNTING = 0, PNL_VIEW_REAL = 1, PNL_VIEW_BOTH = 2 };

typedef struct {
    const char *month;
    uint8_t view;
    int64_t sales;
    uint8_t sales_from[PNL_REGISTERS];
    int64_t tips;
    int64_t purchases[PNL_CLASSES];
    int64_t unclassified;
    uint32_t unclassified_eiks;
    int64_t plain[PNL_PLAIN];
    int64_t undocumented[PNL_UNDOCUMENTED];
} pnl_subject;

static const char *const pnl_register_words[PNL_REGISTERS] = {"bar", "door", "other"};
static const char *const pnl_source_words_of[PNL_SOURCES] = {"fiscal reports", "Z sums", "printed reports",
                                                             "receipts, a report missing"};
static const char *const pnl_class_names[PNL_CLASSES] = {"stock", "rent", "security", "services"};
static const char *const pnl_plain_labels[PNL_PLAIN] = {"Fees", "Salaries", "Contributions", "Other taxes"};
static const char *const pnl_undocumented_labels[PNL_UNDOCUMENTED] = {
    "Undocumented: shift pay", "Undocumented: purchases", "Undocumented: other"};

static void pnl_column(kit_pen *pen, uint8_t key, int64_t cents, bool applies) {
    uint32_t width = applies ? pen_cents_width(cents) : 1u;
    if (width < PNL_FIGURE_COLUMN) pen_spaces(pen, PNL_FIGURE_COLUMN - width);
    if (applies) {
        pen_cents(pen, key, cents);
    } else {
        pen_literal(pen, "-");
    }
}

static void pnl_figures(kit_pen *pen, const pnl_subject *subject, int64_t accounting, int64_t real) {
    if (subject->view != PNL_VIEW_REAL) pnl_column(pen, PNL_KEY_ACCOUNTING, accounting, true);
    if (subject->view != PNL_VIEW_ACCOUNTING) pnl_column(pen, PNL_KEY_REAL, real, true);
}

static void pnl_pad_label(kit_pen *pen, uint32_t start) {
    if (pen->shown - start < PNL_LABEL_COLUMN) pen_spaces(pen, PNL_LABEL_COLUMN - (pen->shown - start));
}

static void pnl_row(kit_pen *pen, const pnl_subject *subject, const char *label, int64_t cents) {
    uint32_t start = pen->shown;
    if (cents == 0) return;
    rows_begin(pen->builder, PNL_SHAPE_ROW);
    pen_literal(pen, label);
    pnl_pad_label(pen, start);
    pnl_figures(pen, subject, cents, cents);
    pen_literal(pen, "\n");
}

static void pnl_purchase_row(kit_pen *pen, const pnl_subject *subject, uint32_t class_index) {
    uint32_t start = pen->shown;
    if (subject->purchases[class_index] == 0) return;
    rows_begin(pen->builder, PNL_SHAPE_ROW);
    pen_literal(pen, "Purchases: ");
    pen_literal(pen, pnl_class_names[class_index]);
    pnl_pad_label(pen, start);
    pnl_figures(pen, subject, subject->purchases[class_index], subject->purchases[class_index]);
    pen_literal(pen, "\n");
}

static void pnl_unclassified_row(kit_pen *pen, const pnl_subject *subject) {
    uint32_t start = pen->shown;
    if (subject->unclassified == 0) return;
    rows_begin(pen->builder, PNL_SHAPE_ROW);
    pen_literal(pen, "Purchases: unclassified (");
    pen_unsigned(pen, PNL_KEY_COUNT, subject->unclassified_eiks);
    pen_literal(pen, subject->unclassified_eiks == 1 ? " EIK)" : " EIKs)");
    pnl_pad_label(pen, start);
    pnl_figures(pen, subject, subject->unclassified, subject->unclassified);
    pen_literal(pen, "\n");
}

static int64_t pnl_result(const pnl_subject *subject) {
    int64_t result = subject->sales + subject->unclassified;
    for (uint32_t index = 0; index < PNL_CLASSES; index++) result += subject->purchases[index];
    for (uint32_t index = 0; index < PNL_PLAIN; index++) result += subject->plain[index];
    return result;
}

static void pnl_undocumented_rows(kit_pen *pen, const pnl_subject *subject) {
    for (uint32_t index = 0; index < PNL_UNDOCUMENTED; index++) {
        if (subject->view == PNL_VIEW_ACCOUNTING || subject->undocumented[index] == 0) continue;
        uint32_t start = pen->shown;
        rows_begin(pen->builder, PNL_SHAPE_ROW);
        pen_literal(pen, pnl_undocumented_labels[index]);
        pnl_pad_label(pen, start);
        if (subject->view != PNL_VIEW_REAL) pnl_column(pen, PNL_KEY_ACCOUNTING, 0, false);
        pnl_column(pen, PNL_KEY_REAL, subject->undocumented[index], true);
        pen_literal(pen, "\n");
    }
}

static void pnl_source_words(kit_pen *pen, uint8_t from) {
    const char *separator = "";
    for (uint32_t bit = 0; bit < PNL_SOURCES; bit++) {
        if ((from & (1u << bit)) == 0) continue;
        pen_literal(pen, separator);
        pen_literal(pen, pnl_source_words_of[bit]);
        separator = " and ";
    }
}

static void pnl_sources(kit_pen *pen, const pnl_subject *subject) {
    const char *separator = "   (";
    for (uint32_t index = 0; index < PNL_REGISTERS; index++) {
        if (subject->sales_from[index] == 0) continue;
        pen_literal(pen, separator);
        pen_literal(pen, pnl_register_words[index]);
        pen_literal(pen, ": ");
        pnl_source_words(pen, subject->sales_from[index]);
        separator = "; ";
    }
    pen_literal(pen, separator[0] == ';' ? ")\n" : "\n");
}

static void pnl_head(kit_pen *pen, const pnl_subject *subject) {
    uint32_t start;
    rows_begin(pen->builder, PNL_SHAPE_HEAD);
    pen_literal(pen, "Profit and loss ");
    pen_text(pen, PNL_KEY_MONTH, core_str_from_cstr(subject->month));
    pen_literal(pen, " (open; figures can still change).\n");
    if (subject->view == PNL_VIEW_BOTH) pen_literal(pen, "                                   accounting      real\n");
    start = pen->shown;
    rows_begin(pen->builder, PNL_SHAPE_ROW);
    pen_literal(pen, "Sales net of VAT");
    pnl_pad_label(pen, start);
    pnl_figures(pen, subject, subject->sales, subject->sales);
    pnl_sources(pen, subject);
}

static void pnl_tips_row(kit_pen *pen, const pnl_subject *subject) {
    uint32_t start = pen->shown;
    if (subject->tips == 0) return;
    rows_begin(pen->builder, PNL_SHAPE_ROW);
    pen_literal(pen, "Tips collected (group A)");
    pnl_pad_label(pen, start);
    pnl_figures(pen, subject, subject->tips, subject->tips);
    pen_literal(pen, "   (passed to staff; not in the result)\n");
}

static void pnl_fill(rows *builder, const void *subject) {
    const pnl_subject *pnl = subject;
    kit_pen pen = {.builder = builder};
    int64_t result = pnl_result(pnl), real = result;
    uint32_t start;
    pnl_head(&pen, pnl);
    pnl_tips_row(&pen, pnl);
    for (uint32_t index = 0; index < PNL_CLASSES; index++) pnl_purchase_row(&pen, pnl, index);
    pnl_unclassified_row(&pen, pnl);
    for (uint32_t index = 0; index < PNL_PLAIN; index++) pnl_row(&pen, pnl, pnl_plain_labels[index], pnl->plain[index]);
    pnl_undocumented_rows(&pen, pnl);
    for (uint32_t index = 0; index < PNL_UNDOCUMENTED; index++) real += pnl->undocumented[index];
    start = pen.shown;
    rows_begin(builder, PNL_SHAPE_ROW);
    pen_literal(&pen, "Result");
    pnl_pad_label(&pen, start);
    pnl_figures(&pen, pnl, result, real);
    pen_literal(&pen, "\n");
}

static pnl_subject pnl_november(uint8_t view) {
    return (pnl_subject){.month = "2026-11",
                         .view = view,
                         .sales = 2145000,
                         .sales_from = {PNL_FISCAL, PNL_ZSUMS, 0},
                         .tips = 182040,
                         .purchases = {-612033, -250000, -135000, -45128},
                         .unclassified = -21240,
                         .unclassified_eiks = 2,
                         .plain = {-14996, -150000, -48000, -3500},
                         .undocumented = {-216000, -18450, 0}};
}

static const char pnl_both_text[] =
    "Profit and loss 2026-11 (open; figures can still change).\n"
    "                                   accounting      real\n"
    "Sales net of VAT                     21450.00  21450.00   (bar: fiscal reports; door: Z sums)\n"
    "Tips collected (group A)              1820.40   1820.40   (passed to staff; not in the result)\n"
    "Purchases: stock                     -6120.33  -6120.33\n"
    "Purchases: rent                      -2500.00  -2500.00\n"
    "Purchases: security                  -1350.00  -1350.00\n"
    "Purchases: services                   -451.28   -451.28\n"
    "Purchases: unclassified (2 EIKs)      -212.40   -212.40\n"
    "Fees                                  -149.96   -149.96\n"
    "Salaries                             -1500.00  -1500.00\n"
    "Contributions                         -480.00   -480.00\n"
    "Other taxes                            -35.00    -35.00\n"
    "Undocumented: shift pay                     -  -2160.00\n"
    "Undocumented: purchases                     -   -184.50\n"
    "Result                                8651.03   6306.53\n";

static void t_the_profit_and_loss_table_aligns_both_columns(ctest_t *test) {
    pnl_subject subject = pnl_november(PNL_VIEW_BOTH);
    CHECK_EQ_STR(test, kit_text_of(pnl_fill, &subject), pnl_both_text);
}

static void t_the_accounting_view_has_one_column_and_no_undocumented_rows(ctest_t *test) {
    pnl_subject subject = pnl_november(PNL_VIEW_ACCOUNTING);
    subject.unclassified_eiks = 1;
    subject.sales_from[1] = PNL_FISCAL | PNL_ZSUMS;
    CHECK_EQ_STR(test, kit_text_of(pnl_fill, &subject),
                 "Profit and loss 2026-11 (open; figures can still change).\n"
                 "Sales net of VAT                     21450.00   (bar: fiscal reports; door: fiscal reports and Z sums)\n"
                 "Tips collected (group A)              1820.40   (passed to staff; not in the result)\n"
                 "Purchases: stock                     -6120.33\n"
                 "Purchases: rent                      -2500.00\n"
                 "Purchases: security                  -1350.00\n"
                 "Purchases: services                   -451.28\n"
                 "Purchases: unclassified (1 EIK)       -212.40\n"
                 "Fees                                  -149.96\n"
                 "Salaries                             -1500.00\n"
                 "Contributions                         -480.00\n"
                 "Other taxes                            -35.00\n"
                 "Result                                8651.03\n");
}

static void t_a_figure_wider_than_its_column_is_not_cut(ctest_t *test) {
    pnl_subject subject = pnl_november(PNL_VIEW_REAL);
    subject.plain[0] = -123456789012;
    CHECK(test, core_str_find(core_str_from_cstr(kit_text_of(pnl_fill, &subject)),
                              core_str_from_cstr("\nFees                               -1234567890.12\n")) != CORE_NPOS);
}

CTEST_SUITE("rows_table",
            {"the_profit_and_loss_table_aligns_both_columns", t_the_profit_and_loss_table_aligns_both_columns},
            {"the_accounting_view_has_one_column_and_no_undocumented_rows",
             t_the_accounting_view_has_one_column_and_no_undocumented_rows},
            {"a_figure_wider_than_its_column_is_not_cut", t_a_figure_wider_than_its_column_is_not_cut})
