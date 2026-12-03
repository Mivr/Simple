#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/monthend/src/monthend_glue.h"

static monthend_mark_row mark_row(const books_monthend_marked *mark, int64_t seconds) {
    monthend_mark_row row;
    memset(&row, 0, sizeof row);
    row.month_day = mark->month_day;
    row.item = mark->item;
    row.action = mark->action;
    row.subject = mark->subject;
    row.report = mark->report;
    row.person = mark->person;
    row.reserved2 = mark->reserved2;
    row.decided_utc = seconds;
    memcpy(row.note, mark->note, sizeof row.note);
    return row;
}

void monthend_fold_mark(monthend_months *months, const books_monthend_marked *mark, int64_t seconds) {
    uint32_t used = monthend_marks_stored(months);
    uint32_t position;
    if (monthend_mark_problem(mark, seconds) != MONTHEND_EMIT) {
        monthend_count_rejected(months);
        return;
    }
    position = monthend_mark_at(months, mark);
    if (position < used) {
        months->marks[position] = mark_row(mark, seconds);
        return;
    }
    if (mark->action == BOOKS_MARK_WITHDRAW || used >= MONTHEND_MARKS_CAP) {
        monthend_count_rejected(months);
        return;
    }
    months->marks[used] = mark_row(mark, seconds);
    months->n_marks = used + 1u;
}

static void insert_class(monthend_months *months, uint32_t position, const books_monthend_class_set *entry) {
    uint32_t used = monthend_classes_stored(months);
    monthend_class_row *row = &months->classes[position];
    memmove(row + 1, row, (size_t)(used - position) * sizeof *row);
    memcpy(row, entry, sizeof *row);
    months->n_classes = used + 1u;
}

void monthend_fold_class(monthend_months *months, const books_monthend_class_set *entry) {
    uint32_t used = monthend_classes_stored(months);
    uint32_t position;
    if (!monthend_class_valid(entry)) {
        monthend_count_rejected(months);
        return;
    }
    position = monthend_class_at(months, entry->eik);
    if (position < used && memcmp(months->classes[position].eik, entry->eik, MONTHEND_EIK_BYTES) == 0) {
        memcpy(&months->classes[position], entry, sizeof months->classes[position]);
        return;
    }
    if (entry->supplier_class == BOOKS_CLASS_NONE) return;
    if (used >= MONTHEND_CLASSES_CAP) {
        monthend_count_rejected(months);
        return;
    }
    insert_class(months, position, entry);
}
