#include <string.h>

#include "systems/club/books/monthend/src/monthend_internal.h"

void monthend_fold_mark(monthend_slice_t *slice, const ev_t *event) {
    monthend_mark_t mark;
    uint32_t used = monthend_marks_used(slice), position;
    if (!ev_get(event, monthend_row(MONTHEND_MARKED), &mark, sizeof mark) ||
        monthend_mark_problem(&mark) != MONTHEND_VALID) {
        monthend_count_rejected(slice);
        return;
    }
    position = monthend_mark_at(slice, &mark);
    if (position < used) {
        slice->marks[position] = mark;
        return;
    }
    if (mark.action == MONTHEND_WITHDRAW || used >= MONTHEND_MARKS_CAP) {
        monthend_count_rejected(slice);
        return;
    }
    slice->marks[used] = mark;
    slice->n_marks = used + 1u;
}

static void insert_class(monthend_slice_t *slice, uint32_t position, const monthend_class_t *entry) {
    uint32_t used = monthend_classes_used(slice);
    monthend_class_t *row = &slice->classes[position];
    memmove(row + 1, row, (size_t)(used - position) * sizeof *row);
    *row = *entry;
    slice->n_classes = used + 1u;
}

void monthend_fold_class(monthend_slice_t *slice, const ev_t *event) {
    monthend_class_t entry;
    uint32_t used = monthend_classes_used(slice), position;
    if (!ev_get(event, monthend_row(MONTHEND_CLASS_SET), &entry, sizeof entry) || !monthend_class_ok(&entry)) {
        monthend_count_rejected(slice);
        return;
    }
    position = monthend_class_at(slice, entry.eik);
    if (position < used && memcmp(slice->classes[position].eik, entry.eik, sizeof entry.eik) == 0) {
        slice->classes[position] = entry;
        return;
    }
    if (entry.class == MONTHEND_CLASS_NONE) return;
    if (used >= MONTHEND_CLASSES_CAP) {
        monthend_count_rejected(slice);
        return;
    }
    insert_class(slice, position, &entry);
}
