#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static void put_closed(model_text *out, const model_state *state, int32_t month) {
    const monthend_month_row *row = monthend_month_of(state->months, month);
    const books_month_figures *figures = &row->figures;
    view_export_model_put(out, "Closed ");
    model_put_day(out, eutime_local_day(row->closed_utc, VIEW_EXPORT_UTC_OFFSET_S));
    view_export_model_put(out, " ");
    model_put_clock(out, row->closed_utc);
    view_export_model_put(out, " by ");
    view_export_model_put_person(out, state, row->closed_by);
    view_export_model_put(out, " (close ");
    model_put_number(out, row->closes);
    view_export_model_put(out, ").\nFigures: bank net ");
    view_export_model_put_euro(out, figures->bank_net_cents);
    view_export_model_put(out, "; cash net ");
    view_export_model_put_euro(out, figures->cash_net_cents);
    view_export_model_put(out, "; invoices ");
    view_export_model_put_euro(out, figures->invoices_euro_cents);
    view_export_model_put(out, "; receipts ");
    view_export_model_put_euro(out, figures->receipts_cents);
    view_export_model_put(out, "; fiscal ");
    view_export_model_put_euro(out, figures->fiscal_cents);
    view_export_model_put(out, ".\n");
}

static void put_parts(model_text *out, const model_state *state, int32_t month) {
    model_csv bank = view_export_model_counted(state, month, model_bank);
    view_export_model_put(out, "Part files: ");
    view_export_model_put_count(out, view_export_model_counted(state, month, model_files).rows_done, "file", "files");
    view_export_model_put(out, ".\nPart bank_lines: ");
    view_export_model_put_count(out, bank.rows_done, "line", "lines");
    view_export_model_put(out, ", in ");
    view_export_model_put_euro(out, bank.in_cents);
    view_export_model_put(out, ", out ");
    view_export_model_put_euro(out, bank.out_cents);
    view_export_model_put(out, ", ");
    if (bank.not_matched == 0u) view_export_model_put(out, "all matched");
    if (bank.not_matched != 0u) {
        model_put_number(out, bank.not_matched);
        view_export_model_put(out, " not matched");
    }
    view_export_model_put(out, ".\nPart fiscal: ");
    view_export_model_put_count(out, view_export_model_counted(state, month, model_fiscal).rows_done, "row", "rows");
    view_export_model_put(out, ".\n");
}

static void put_documents(model_text *out, const model_state *state, int32_t month) {
    model_csv purchases = view_export_model_counted(state, month, model_purchases);
    model_csv cash = view_export_model_counted(state, month, model_cash);
    view_export_model_put(out, "Part purchases: ");
    view_export_model_put_count(out, purchases.rows_done, "invoice", "invoices");
    view_export_model_put(out, ", gross ");
    view_export_model_put_euro(out, purchases.in_cents);
    view_export_model_put(out, ".\nPart cash: ");
    view_export_model_put_count(out, cash.entries, "entry", "entries");
    view_export_model_put(out, ", ");
    view_export_model_put_count(out, cash.counts, "count", "counts");
    view_export_model_put(out, ", cash without documents ");
    view_export_model_put_euro(out, model_cash_without_documents(state, month));
    view_export_model_put(out, ".\n");
}

static void put_subject(model_text *out, const model_state *state, const monthend_mark_row *mark) {
    if (mark->subject == 0u) return;
    view_export_model_put(out, " for ");
    if (mark->item == BOOKS_ITEM_STATEMENTS) {
        model_put_account(out, state, mark->subject);
        return;
    }
    model_put_device(out, state, mark->subject);
    if (mark->report == BOOKS_REPORT_BOTH) return;
    view_export_model_put(out, " (");
    view_export_model_put(out, model_kind_word(mark->report));
    view_export_model_put(out, " report)");
}

static void put_waiver(model_text *out, const model_state *state, const monthend_mark_row *mark) {
    const char *stop = memchr(mark->note, 0, sizeof mark->note);
    view_export_model_put(out, "Waived: ");
    model_put_str(out, monthend_item_name(mark->item));
    put_subject(out, state, mark);
    view_export_model_put(out, " by ");
    view_export_model_put_person(out, state, mark->person);
    view_export_model_put(out, " on ");
    model_put_day(out, eutime_local_day(mark->decided_utc, VIEW_EXPORT_UTC_OFFSET_S));
    view_export_model_put(out, ": ");
    model_put_str(out, (core_str_t){mark->note, stop == NULL ? sizeof mark->note : (size_t)(stop - mark->note)});
    view_export_model_put(out, ".\n");
}

static void put_transit(model_text *out, const model_state *state, int32_t month) {
    recon_in_transit transit;
    if (!recon_transit(state->matches, month, &transit) || transit.count == 0u) {
        view_export_model_put(out, "In transit: none.\n");
        return;
    }
    view_export_model_put(out, "In transit: ");
    view_export_model_put_count(out, transit.count, "own transfer", "own transfers");
    view_export_model_put(out, ", ");
    view_export_model_put_euro(out, transit.euro_cents);
    view_export_model_put(out, ".\n");
}

void model_manifest(model_text *out, const model_state *state, int32_t month) {
    const monthend_months *months = state->months;
    view_export_model_put(out, "Package ");
    view_export_model_put_month(out, month);
    view_export_model_put(out, "\n");
    put_closed(out, state, month);
    put_parts(out, state, month);
    put_documents(out, state, month);
    view_export_model_accounts(out, state, month);
    model_devices(out, state, month);
    for (uint32_t place = 0; place < months->n_marks; place++) {
        const monthend_mark_row *mark = &months->marks[place];
        if (mark->month_day == month && mark->action == BOOKS_MARK_WAIVE) put_waiver(out, state, mark);
    }
    put_transit(out, state, month);
    view_export_model_put(out, "Staff schedule and hours: labour export.\n");
}
