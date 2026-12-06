#include "lib/view/words/words.h"
#include "systems/money/books/books_labels/books_labels.h"

static void books_labels_put_printed(rows *builder, books_labels_keys keys, const books_labels_report *report) {
    static const words_noun figures = {"figure to check", "figures to check"};
    rows_literal(builder, "printed (");
    if (report->file == 0u) {
        rows_literal(builder, "journal");
    } else {
        rows_literal(builder, "file ");
        rows_unsigned(builder, keys.number, report->file);
    }
    if (report->checked) rows_literal(builder, ", checked");
    if (!report->checked && report->to_check != 0u) {
        rows_literal(builder, ", ");
        words_put_count(builder, keys.number, report->to_check, &figures);
    }
    rows_literal(builder, ")");
}

static void books_labels_put_zsum(rows *builder, books_labels_keys keys, const books_labels_report *report) {
    if (report->z_count == 0u) {
        rows_literal(builder, "Z sum, no Z reports");
        return;
    }
    rows_literal(builder, "Z sum Z ");
    rows_unsigned(builder, keys.number, report->first_z);
    rows_literal(builder, "-");
    rows_unsigned(builder, keys.number, report->last_z);
    rows_literal(builder, " (");
    rows_unsigned(builder, keys.number, report->z_count);
    rows_literal(builder, ")");
}

void books_labels_put_held(rows *builder, books_labels_keys keys, const books_labels_held *held) {
    rows_literal(builder, books_labels_kind_word(held->kind));
    rows_literal(builder, " ");
    for (size_t index = 0; index < held->count; index++) {
        const books_labels_report *report = &held->reports[index];
        if (index > 0u) rows_literal(builder, " and ");
        if (report->zsum) books_labels_put_zsum(builder, keys, report);
        if (!report->zsum) books_labels_put_printed(builder, keys, report);
        if (report->lev) rows_literal(builder, " in BGN");
    }
    if (held->count == 0u) rows_literal(builder, held->waived ? "waived" : "missing");
}

static void books_labels_put_subject(rows *builder, books_labels_keys keys, const books_labels_waiver *waiver) {
    if (waiver->subject == 0u) return;
    rows_literal(builder, " for ");
    if (waiver->of_account) {
        books_labels_put_account(builder, keys, waiver->subject_label, waiver->subject);
        return;
    }
    books_labels_put_device(builder, keys, waiver->subject_label, waiver->subject);
    if (waiver->report == BOOKS_LABELS_REPORT_BOTH) return;
    rows_literal(builder, " (");
    rows_literal(builder, books_labels_kind_word(waiver->report));
    rows_literal(builder, " report)");
}

void books_labels_put_waiver(rows *builder, books_labels_keys keys, const books_labels_waiver *waiver) {
    books_labels_put_subject(builder, keys, waiver);
    rows_literal(builder, " by ");
    books_labels_put_person(builder, keys, waiver->venue, waiver->person);
    rows_literal(builder, " on ");
    words_put_date(builder, keys.date, waiver->day);
    rows_literal(builder, ": ");
    rows_text(builder, keys.note, waiver->note);
    rows_literal(builder, ".");
}
