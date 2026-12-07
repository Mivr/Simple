#include <stdio.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_pnl/tests/view_pnl_model.h"

enum { LABEL = 35, FIGURE = 10 };

static const char *const registers[] = {"door", "bar", "other"};
static const char *const sources[] = {"fiscal reports", "Z sums", "printed reports", "receipts, a report missing"};

static void pad_to(model_text *out, size_t column) {
    size_t start = out->used;
    while (start > 0u && out->text[start - 1u] != '\n') start--;
    while (out->used - start < column && out->used + 1u < MODEL_TEXT_BYTES) out->text[out->used++] = ' ';
}

static void figure(model_text *out, int64_t cents, bool applies) {
    char shown[64] = "-";
    model_text part = {shown, 0};
    if (applies) {
        model_put_cents(&part, cents);
        shown[part.used] = 0;
    }
    for (size_t width = strlen(shown); width < FIGURE; width++) view_pnl_model_put(out, " ");
    view_pnl_model_put(out, shown);
}

static void figures_for(model_text *out, uint8_t view, int64_t accounting, int64_t real) {
    if (view != BOOKS_VIEW_REAL) figure(out, accounting, true);
    if (view != BOOKS_VIEW_ACCOUNTING) figure(out, real, true);
}

static void line(model_text *out, uint8_t view, const char *label, int64_t cents) {
    view_pnl_model_put(out, label);
    pad_to(out, LABEL);
    figures_for(out, view, cents, cents);
}

static void put_sources(model_text *out, uint8_t from) {
    const char *separator = "";
    for (size_t bit = 0; bit < 4u; bit++) {
        if ((from & (1u << bit)) == 0u) continue;
        view_pnl_model_put(out, separator);
        view_pnl_model_put(out, sources[bit]);
        separator = " and ";
    }
}

static void sales_row(model_text *out, uint8_t view, const model_figures *figures) {
    static const uint8_t order[3] = {BOOKS_REGISTER_BAR, BOOKS_REGISTER_DOOR, BOOKS_REGISTER_OTHER};
    const char *separator = "   (";
    line(out, view, "Sales net of VAT", figures->sales);
    for (size_t place = 0; place < 3u; place++) {
        uint8_t from = figures->from[order[place] - 1u];
        if (from == 0u) continue;
        view_pnl_model_put(out, separator);
        view_pnl_model_put(out, registers[order[place] - 1u]);
        view_pnl_model_put(out, ": ");
        put_sources(out, from);
        separator = "; ";
    }
    view_pnl_model_put(out, separator[0] == ';' ? ")\n" : "\n");
}

static void purchase_rows(model_text *out, uint8_t view, const model_figures *figures) {
    for (uint8_t kind = BOOKS_CLASS_STOCK; kind <= BOOKS_CLASS_OTHER; kind++) {
        core_str_t name = monthend_class_name(kind);
        char label[64] = "Purchases: ";
        if (kind == BOOKS_CLASS_FEES || figures->purchases[kind] == 0) continue;
        memcpy(label + strlen(label), name.ptr, name.len);
        line(out, view, label, figures->purchases[kind]);
        view_pnl_model_put(out, "\n");
    }
    if (figures->purchases[BOOKS_CLASS_NONE] == 0) return;
    {
        char label[64];
        (void)snprintf(label, sizeof label, "Purchases: unclassified (%u EIK%s)", figures->eiks, figures->eiks == 1u ? "" : "s");
        line(out, view, label, figures->purchases[BOOKS_CLASS_NONE]);
        view_pnl_model_put(out, "\n");
    }
}

static void optional_row(model_text *out, uint8_t view, const char *label, int64_t cents) {
    if (cents == 0) return;
    line(out, view, label, cents);
    view_pnl_model_put(out, "\n");
}

static int64_t result_of(const model_figures *figures) {
    int64_t result = model_add(figures->sales, figures->fees);
    result = model_add(result, figures->salaries);
    result = model_add(result, figures->contributions);
    result = model_add(result, figures->other_taxes);
    for (size_t slot = 0; slot < MODEL_CLASSES; slot++) result = model_add(result, figures->purchases[slot]);
    return result;
}

static int64_t real_rows(model_text *out, uint8_t view, const model_figures *figures, int64_t result) {
    static const char *const labels[3] = {"Undocumented: shift pay", "Undocumented: purchases", "Undocumented: other"};
    int64_t real = result;
    for (size_t kind = 0; kind < 3u; kind++) {
        real = model_add(real, figures->undocumented[kind]);
        if (view == BOOKS_VIEW_ACCOUNTING || figures->undocumented[kind] == 0) continue;
        view_pnl_model_put(out, labels[kind]);
        pad_to(out, LABEL);
        if (view != BOOKS_VIEW_REAL) figure(out, 0, false);
        figure(out, figures->undocumented[kind], true);
        view_pnl_model_put(out, "\n");
    }
    return real;
}

void model_rows(model_text *out, uint8_t view, const model_figures *figures) {
    int64_t result = result_of(figures);
    int64_t real;
    sales_row(out, view, figures);
    if (figures->tips != 0) {
        line(out, view, "Tips collected (group A)", figures->tips);
        view_pnl_model_put(out, "   (passed to staff; not in the result)\n");
    }
    purchase_rows(out, view, figures);
    optional_row(out, view, "Fees", figures->fees);
    optional_row(out, view, "Salaries", figures->salaries);
    optional_row(out, view, "Contributions", figures->contributions);
    optional_row(out, view, "Other taxes", figures->other_taxes);
    real = real_rows(out, view, figures, result);
    view_pnl_model_put(out, "Result");
    pad_to(out, LABEL);
    figures_for(out, view, result, real);
    view_pnl_model_put(out, "\n");
}
