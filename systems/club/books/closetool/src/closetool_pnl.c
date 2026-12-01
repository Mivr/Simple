#include "systems/club/books/closetool/src/closetool_pnl.h"

enum { VIEW_ACCOUNTING = 0, VIEW_REAL = 1, VIEW_BOTH = 2 };

static const char *const pnl_args[] = {"month", "view"};
static const char *const view_words[] = {"accounting", "real", "both"};
static const char *const undocumented_labels[CLOSETOOL_PNL_UNDOCUMENTED] = {
    "Undocumented: shift pay", "Undocumented: purchases", "Undocumented: other"};
static const uint8_t note_registers[CLOSETOOL_PNL_REGISTERS] = {SALES_REG_BAR, SALES_REG_DOOR, SALES_REG_OTHER};

typedef struct {
    core_buf_t *text;
    uint8_t view;
} closetool_rows_t;

static void put_figures(const closetool_rows_t *rows, int64_t accounting, int64_t real, bool in_accounting) {
    if (rows->view != VIEW_REAL) closetool_put_column(rows->text, accounting, in_accounting);
    if (rows->view != VIEW_ACCOUNTING) closetool_put_column(rows->text, real, true);
}

static void put_row(const closetool_rows_t *rows, const char *label, int64_t cents, bool always) {
    if (cents == 0 && !always) return;
    closetool_put_padded(rows->text, label, CLOSETOOL_LABEL_COLUMN);
    put_figures(rows, cents, cents, true);
    core_buf_put_char(rows->text, '\n');
}

static void put_sources(core_buf_t *text, uint8_t from) {
    static const char *const words[] = {"fiscal reports", "Z sums", "printed reports", "receipts, a report missing"};
    const char *separator = "";
    size_t bit;
    for (bit = 0; bit < sizeof words / sizeof words[0]; bit++) {
        if ((from & (1u << bit)) == 0) continue;
        closetool_put(text, separator);
        closetool_put(text, words[bit]);
        separator = " and ";
    }
}

static void put_sales_row(const closetool_rows_t *rows, const closetool_pnl_t *pnl) {
    const char *separator = "   (";
    size_t index;
    closetool_put_padded(rows->text, "Sales net of VAT", CLOSETOOL_LABEL_COLUMN);
    put_figures(rows, pnl->sales, pnl->sales, true);
    for (index = 0; index < CLOSETOOL_PNL_REGISTERS; index++) {
        uint8_t from = pnl->sales_from[note_registers[index] - 1u];
        if (from == 0) continue;
        closetool_put(rows->text, separator);
        closetool_put(rows->text, closetool_register_word(note_registers[index]));
        closetool_put(rows->text, ": ");
        put_sources(rows->text, from);
        separator = "; ";
    }
    closetool_put_line(rows->text, separator[0] == ';' ? ")" : "");
}

static void put_tips_row(const closetool_rows_t *rows, const closetool_pnl_t *pnl) {
    if (pnl->tips == 0) return;
    closetool_put_padded(rows->text, "Tips collected (group A)", CLOSETOOL_LABEL_COLUMN);
    put_figures(rows, pnl->tips, pnl->tips, true);
    closetool_put_line(rows->text, "   (passed to staff; not in the result)");
}

static void put_purchase_rows(const closetool_rows_t *rows, const closetool_pnl_t *pnl) {
    char label[CLOSETOOL_LABEL_COLUMN + 1];
    core_buf_t named;
    uint8_t class_kind;
    for (class_kind = MONTHEND_CLASS_STOCK; class_kind <= MONTHEND_CLASS_OTHER; class_kind++) {
        if (class_kind == MONTHEND_CLASS_FEES || pnl->purchases[class_kind] == 0) continue;
        if (!core_buf_init(&named, label, sizeof label)) return;
        closetool_put(&named, "Purchases: ");
        closetool_put_str(&named, monthend_class_name(class_kind));
        put_row(rows, core_buf_cstr(&named), pnl->purchases[class_kind], false);
    }
    if (pnl->purchases[CLOSETOOL_PNL_UNCLASSIFIED] == 0 || !core_buf_init(&named, label, sizeof label)) return;
    closetool_put(&named, "Purchases: unclassified (");
    closetool_put_count(&named, pnl->unclassified_eiks, "EIK", "EIKs");
    closetool_put(&named, ")");
    put_row(rows, core_buf_cstr(&named), pnl->purchases[CLOSETOOL_PNL_UNCLASSIFIED], false);
}

static void put_rows(const closetool_rows_t *rows, const closetool_pnl_t *pnl) {
    int64_t result = closetool_pnl_result(pnl), real = result;
    size_t kind;
    put_sales_row(rows, pnl);
    put_tips_row(rows, pnl);
    put_purchase_rows(rows, pnl);
    put_row(rows, "Fees", pnl->fees, false);
    put_row(rows, "Salaries", pnl->salaries, false);
    put_row(rows, "Contributions", pnl->contributions, false);
    put_row(rows, "Other taxes", pnl->other_taxes, false);
    for (kind = 0; kind < CLOSETOOL_PNL_UNDOCUMENTED; kind++) {
        real += pnl->undocumented[kind];
        if (rows->view == VIEW_ACCOUNTING || pnl->undocumented[kind] == 0) continue;
        closetool_put_padded(rows->text, undocumented_labels[kind], CLOSETOOL_LABEL_COLUMN);
        put_figures(rows, 0, pnl->undocumented[kind], false);
        core_buf_put_char(rows->text, '\n');
    }
    closetool_put_padded(rows->text, "Result", CLOSETOOL_LABEL_COLUMN);
    put_figures(rows, result, real, true);
    core_buf_put_char(rows->text, '\n');
}

static void put_first_line(closetool_run_t *run, int32_t month, core_buf_t *text) {
    const monthend_month_t *row = monthend_month(run->months, month);
    bool closed = monthend_month_closed(run->months, month);
    closetool_put(text, "Profit and loss ");
    closetool_put_month(text, month);
    if (!closed || row == NULL) {
        closetool_put_line(text, " (open; figures can still change).");
        return;
    }
    closetool_put(text, " (closed on ");
    closetool_put_date(text, closetool_local_day(row->closed_utc));
    if (closetool_check(run, month) && run->ctx->check.changed) closetool_put(text, "; figures changed since");
    closetool_put_line(text, ").");
}

bool closetool_pnl(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    closetool_pnl_t pnl;
    closetool_rows_t rows = {text, VIEW_ACCOUNTING};
    int32_t month = 0;
    if (!closetool_args_known(args, pnl_args, sizeof pnl_args / sizeof pnl_args[0], text)) return false;
    if (!closetool_month_needed(run, args, false, &month, text)) return false;
    if (closetool_arg_word(args, "view", view_words, 3, &rows.view) == CLOSETOOL_ARG_BAD) {
        return closetool_fail(text, "view: give accounting, real or both.");
    }
    if (!closetool_pnl_sums(run, month, &pnl)) return closetool_fail(text, "Refused: the figures could not be computed.");
    put_first_line(run, month, text);
    if (rows.view == VIEW_BOTH) closetool_put_line(text, "                                   accounting      real");
    put_rows(&rows, &pnl);
    return closetool_put_pnl_notes(text, run, month, &pnl, rows.view != VIEW_ACCOUNTING);
}
