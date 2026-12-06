#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/tests/view_export_model.h"

static void put_closed(model_text *out, const model_state *state, int32_t month) {
    const monthend_month_row *row = monthend_month_of(state->months, month);
    const books_month_figures *figures = &row->figures;
    model_put(out, "Closed ");
    model_put_day(out, eutime_local_day(row->closed_utc, VIEW_EXPORT_UTC_OFFSET_S));
    model_put(out, " ");
    model_put_clock(out, row->closed_utc);
    model_put(out, " by ");
    model_put_person(out, state, row->closed_by);
    model_put(out, " (close ");
    model_put_number(out, row->closes);
    model_put(out, ").\nFigures: bank net ");
    model_put_euro(out, figures->bank_net_cents);
    model_put(out, "; cash net ");
    model_put_euro(out, figures->cash_net_cents);
    model_put(out, "; invoices ");
    model_put_euro(out, figures->invoices_euro_cents);
    model_put(out, "; receipts ");
    model_put_euro(out, figures->receipts_cents);
    model_put(out, "; fiscal ");
    model_put_euro(out, figures->fiscal_cents);
    model_put(out, ".\n");
}

static void put_parts(model_text *out, const model_state *state, int32_t month) {
    model_csv bank = model_counted(state, month, model_bank);
    model_put(out, "Part files: ");
    model_put_count(out, model_counted(state, month, model_files).rows_done, "file", "files");
    model_put(out, ".\nPart bank_lines: ");
    model_put_count(out, bank.rows_done, "line", "lines");
    model_put(out, ", in ");
    model_put_euro(out, bank.in_cents);
    model_put(out, ", out ");
    model_put_euro(out, bank.out_cents);
    model_put(out, ", ");
    if (bank.not_matched == 0u) model_put(out, "all matched");
    if (bank.not_matched != 0u) {
        model_put_number(out, bank.not_matched);
        model_put(out, " not matched");
    }
    model_put(out, ".\nPart fiscal: ");
    model_put_count(out, model_counted(state, month, model_fiscal).rows_done, "row", "rows");
    model_put(out, ".\n");
}

static void put_documents(model_text *out, const model_state *state, int32_t month) {
    model_csv purchases = model_counted(state, month, model_purchases);
    model_csv cash = model_counted(state, month, model_cash);
    model_put(out, "Part purchases: ");
    model_put_count(out, purchases.rows_done, "invoice", "invoices");
    model_put(out, ", gross ");
    model_put_euro(out, purchases.in_cents);
    model_put(out, ".\nPart cash: ");
    model_put_count(out, cash.entries, "entry", "entries");
    model_put(out, ", ");
    model_put_count(out, cash.counts, "count", "counts");
    model_put(out, ", cash without documents ");
    model_put_euro(out, model_cash_without_documents(state, month));
    model_put(out, ".\n");
}

static void put_subject(model_text *out, const model_state *state, const monthend_mark_row *mark) {
    if (mark->subject == 0u) return;
    model_put(out, " for ");
    if (mark->item == BOOKS_ITEM_STATEMENTS) {
        model_put_account(out, state, mark->subject);
        return;
    }
    model_put_device(out, state, mark->subject);
    if (mark->report == BOOKS_REPORT_BOTH) return;
    model_put(out, " (");
    model_put(out, model_kind_word(mark->report));
    model_put(out, " report)");
}

static void put_waiver(model_text *out, const model_state *state, const monthend_mark_row *mark) {
    const char *stop = memchr(mark->note, 0, sizeof mark->note);
    model_put(out, "Waived: ");
    model_put_str(out, monthend_item_name(mark->item));
    put_subject(out, state, mark);
    model_put(out, " by ");
    model_put_person(out, state, mark->person);
    model_put(out, " on ");
    model_put_day(out, eutime_local_day(mark->decided_utc, VIEW_EXPORT_UTC_OFFSET_S));
    model_put(out, ": ");
    model_put_str(out, (core_str_t){mark->note, stop == NULL ? sizeof mark->note : (size_t)(stop - mark->note)});
    model_put(out, ".\n");
}

static void put_transit(model_text *out, const model_state *state, int32_t month) {
    recon_in_transit transit;
    if (!recon_transit(state->matches, month, &transit) || transit.count == 0u) {
        model_put(out, "In transit: none.\n");
        return;
    }
    model_put(out, "In transit: ");
    model_put_count(out, transit.count, "own transfer", "own transfers");
    model_put(out, ", ");
    model_put_euro(out, transit.euro_cents);
    model_put(out, ".\n");
}

void model_manifest(model_text *out, const model_state *state, int32_t month) {
    const monthend_months *months = state->months;
    model_put(out, "Package ");
    model_put_month(out, month);
    model_put(out, "\n");
    put_closed(out, state, month);
    put_parts(out, state, month);
    put_documents(out, state, month);
    model_accounts(out, state, month);
    model_devices(out, state, month);
    for (uint32_t place = 0; place < months->n_marks; place++) {
        const monthend_mark_row *mark = &months->marks[place];
        if (mark->month_day == month && mark->action == BOOKS_MARK_WAIVE) put_waiver(out, state, mark);
    }
    put_transit(out, state, month);
    model_put(out, "Staff schedule and hours: labour export.\n");
}
