#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/view_export/src/view_export_glue.h"

static void view_export_put_euro_after(rows *builder, const char *words, int64_t cents) {
    rows_literal(builder, words);
    words_put_euro(builder, VIEW_EXPORT_KEY_AMOUNT, cents);
}

static void view_export_put_figures(rows *builder, const books_month_figures *figures);

static void view_export_put_closed(rows *builder, const view_export_inputs *reads, int32_t month) {
    const monthend_month_row *row = monthend_month_of(reads->months, month);
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Closed ");
    words_put_date(builder, VIEW_EXPORT_KEY_DATE, eutime_local_day(row->closed_utc, VIEW_EXPORT_UTC_OFFSET_S));
    rows_literal(builder, " ");
    words_put_clock(builder, VIEW_EXPORT_KEY_DATE, row->closed_utc, VIEW_EXPORT_UTC_OFFSET_S);
    rows_literal(builder, " by ");
    books_labels_put_person(builder, view_export_label_keys, reads->venue, row->closed_by);
    rows_literal(builder, " (close ");
    rows_unsigned(builder, VIEW_EXPORT_KEY_NUMBER, row->closes);
    rows_literal(builder, ").\n");
    view_export_put_figures(builder, &row->figures);
}

static void view_export_put_figures(rows *builder, const books_month_figures *figures) {
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    view_export_put_euro_after(builder, "Figures: bank net ", figures->bank_net_cents);
    view_export_put_euro_after(builder, "; cash net ", figures->cash_net_cents);
    view_export_put_euro_after(builder, "; invoices ", figures->invoices_euro_cents);
    view_export_put_euro_after(builder, "; receipts ", figures->receipts_cents);
    view_export_put_euro_after(builder, "; fiscal ", figures->fiscal_cents);
    rows_literal(builder, ".\n");
}

static view_export_csv view_export_counted(const view_export_inputs *reads, int32_t month, view_export_part part) {
    view_export_csv csv;
    view_export_csv_start(&csv, NULL, reads, month);
    part(&csv);
    return csv;
}

static void view_export_put_part(rows *builder, const char *head, uint32_t count, const words_noun *noun) {
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, head);
    words_put_count(builder, VIEW_EXPORT_KEY_NUMBER, count, noun);
}

static void view_export_put_bank_part(rows *builder, const view_export_inputs *reads, int32_t month) {
    static const words_noun lines = {"line", "lines"};
    view_export_csv csv = view_export_counted(reads, month, view_export_bank);
    view_export_put_part(builder, "Part bank_lines: ", csv.rows_done, &lines);
    view_export_put_euro_after(builder, ", in ", csv.in_cents);
    view_export_put_euro_after(builder, ", out ", csv.out_cents);
    rows_literal(builder, ", ");
    if (csv.not_matched == 0u) rows_literal(builder, "all matched");
    if (csv.not_matched != 0u) rows_unsigned(builder, VIEW_EXPORT_KEY_NUMBER, csv.not_matched);
    if (csv.not_matched != 0u) rows_literal(builder, " not matched");
    rows_literal(builder, ".\n");
}

static void view_export_put_parts(rows *builder, const view_export_inputs *reads, int32_t month) {
    static const words_noun files = {"file", "files"};
    static const words_noun fiscal_rows = {"row", "rows"};
    view_export_put_part(builder, "Part files: ", view_export_counted(reads, month, view_export_files).rows_done, &files);
    rows_literal(builder, ".\n");
    view_export_put_bank_part(builder, reads, month);
    view_export_put_part(builder, "Part fiscal: ", view_export_counted(reads, month, view_export_fiscal).rows_done,
                         &fiscal_rows);
    rows_literal(builder, ".\n");
}

static void view_export_put_documents(rows *builder, const view_export_inputs *reads, int32_t month) {
    static const words_noun invoices = {"invoice", "invoices"};
    static const words_noun entries = {"entry", "entries"};
    static const words_noun counts = {"count", "counts"};
    view_export_csv csv = view_export_counted(reads, month, view_export_purchases);
    view_export_put_part(builder, "Part purchases: ", csv.rows_done, &invoices);
    view_export_put_euro_after(builder, ", gross ", csv.in_cents);
    rows_literal(builder, ".\n");
    csv = view_export_counted(reads, month, view_export_cash);
    view_export_put_part(builder, "Part cash: ", csv.entries, &entries);
    rows_literal(builder, ", ");
    words_put_count(builder, VIEW_EXPORT_KEY_NUMBER, csv.counts, &counts);
    view_export_put_euro_after(builder, ", cash without documents ", view_export_cash_without_documents(reads, month));
    rows_literal(builder, ".\n");
}

static core_str_t view_export_note_of(const char *bytes, size_t cap) {
    const char *stop = memchr(bytes, 0, cap);
    return (core_str_t){bytes, stop == NULL ? cap : (size_t)(stop - bytes)};
}

static void view_export_put_waiver(rows *builder, const view_export_inputs *reads, const monthend_mark_row *mark) {
    books_labels_waiver waiver = {.venue = reads->venue, .subject = mark->subject, .person = mark->person,
                                  .of_account = mark->item == BOOKS_ITEM_STATEMENTS, .report = mark->report};
    waiver.day = eutime_local_day(mark->decided_utc, VIEW_EXPORT_UTC_OFFSET_S);
    waiver.note = view_export_note_of(mark->note, sizeof mark->note);
    if (waiver.of_account) bankbook_account_label(reads->book, mark->subject, &waiver.subject_label);
    if (!waiver.of_account) waiver.subject_label = fiscal_device_label(reads->fiscal, mark->subject);
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Waived: ");
    rows_text(builder, VIEW_EXPORT_KEY_TEXT, monthend_item_name(mark->item));
    books_labels_put_waiver(builder, view_export_label_keys, &waiver);
    rows_literal(builder, "\n");
}

static void view_export_put_waivers(rows *builder, const view_export_inputs *reads, int32_t month) {
    const monthend_months *months = reads->months;
    for (uint32_t place = 0; place < months->n_marks && place < MONTHEND_MARKS_CAP; place++) {
        const monthend_mark_row *mark = &months->marks[place];
        if (mark->month_day == month && mark->action == BOOKS_MARK_WAIVE) view_export_put_waiver(builder, reads, mark);
    }
}

static void view_export_put_transit(rows *builder, const view_export_inputs *reads, int32_t month) {
    static const words_noun transfers = {"own transfer", "own transfers"};
    recon_in_transit transit;
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    if (!recon_transit(reads->matches, month, &transit) || transit.count == 0u) {
        rows_literal(builder, "In transit: none.\n");
        return;
    }
    rows_literal(builder, "In transit: ");
    words_put_count(builder, VIEW_EXPORT_KEY_NUMBER, transit.count, &transfers);
    view_export_put_euro_after(builder, ", ", transit.euro_cents);
    rows_literal(builder, ".\n");
}

void view_export_manifest(rows *builder, const view_export_inputs *reads, int32_t month) {
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Package ");
    words_put_month(builder, VIEW_EXPORT_KEY_DATE, month);
    rows_literal(builder, "\n");
    view_export_put_closed(builder, reads, month);
    view_export_put_parts(builder, reads, month);
    view_export_put_documents(builder, reads, month);
    view_export_put_accounts(builder, reads, month);
    view_export_put_devices(builder, reads, month);
    view_export_put_waivers(builder, reads, month);
    view_export_put_transit(builder, reads, month);
    rows_begin(builder, VIEW_EXPORT_SHAPE_LINE);
    rows_literal(builder, "Staff schedule and hours: labour export.\n");
}
