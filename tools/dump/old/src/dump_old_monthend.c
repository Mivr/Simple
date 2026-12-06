#include "systems/club/books/monthend/monthend.h"
#include "tools/dump/old/src/dump_old_walk.h"

static bool mark_used(const void *item) {
    return ((const monthend_mark_t *)item)->month_day != 0;
}

static int mark_order(const void *left, const void *right) {
    const monthend_mark_t *first = left;
    const monthend_mark_t *second = right;
    int order = dump_old_order_signed(first->month_day, second->month_day);
    if (order == 0) order = dump_old_order_unsigned(first->item, second->item);
    if (order == 0) order = dump_old_order_unsigned(first->subject, second->subject);
    if (order == 0) order = dump_old_order_unsigned(first->report, second->report);
    return order;
}

static void figures(dump_old_writer *writer, const monthend_figures_t *held) {
    dump_old_signed(writer, "bank_net", held->bank_net_cents);
    dump_old_signed(writer, "cash_net", held->cash_net_cents);
    dump_old_signed(writer, "invoices_euro", held->invoices_euro_cents);
    dump_old_signed(writer, "receipts", held->receipts_cents);
    dump_old_signed(writer, "fiscal", held->fiscal_cents);
    dump_old_signed(writer, "undocumented", held->undocumented_cents);
    dump_old_signed(writer, "shift_pay", held->shift_pay_cents);
}

static void print_month(dump_old_writer *writer, const monthend_month_t *month) {
    dump_old_begin(writer, "monthend.month");
    dump_old_signed(writer, "month", month->month_day);
    dump_old_unsigned(writer, "state", month->state);
    dump_old_unsigned(writer, "closes", month->closes);
    dump_old_unsigned(writer, "reopens", month->reopens);
    dump_old_unsigned(writer, "closed_by", month->closed_by);
    dump_old_unsigned(writer, "reopened_by", month->reopened_by);
    dump_old_signed(writer, "closed", month->closed_utc);
    dump_old_signed(writer, "reopened", month->reopened_utc);
    figures(writer, &month->figures);
    dump_old_end(writer);
}

static void print_mark(dump_old_writer *writer, const monthend_mark_t *mark) {
    dump_old_begin(writer, "monthend.mark");
    dump_old_signed(writer, "month", mark->month_day);
    dump_old_unsigned(writer, "item", mark->item);
    dump_old_unsigned(writer, "subject", mark->subject);
    dump_old_unsigned(writer, "report", mark->report);
    dump_old_unsigned(writer, "action", mark->action);
    dump_old_unsigned(writer, "person", mark->person);
    dump_old_signed(writer, "decided", mark->decided_utc);
    dump_old_text(writer, "note", mark->note, sizeof mark->note);
    dump_old_end(writer);
}

static void print_marks(dump_old_writer *writer, const monthend_slice_t *slice) {
    size_t count = dump_old_clamp(slice->n_marks, MONTHEND_MARKS_CAP);
    dump_old_walk walk = {slice->marks, sizeof slice->marks[0], count, mark_used, mark_order};
    const void *mark = dump_old_walk_next(&walk, NULL);
    while (mark != NULL && dump_old_status(writer) == DUMP_OLD_OK) {
        print_mark(writer, mark);
        mark = dump_old_walk_next(&walk, mark);
    }
}

static void print_class(dump_old_writer *writer, const monthend_class_t *entry) {
    dump_old_begin(writer, "monthend.class");
    dump_old_text(writer, "eik", entry->eik, sizeof entry->eik);
    dump_old_unsigned(writer, "class", entry->class);
    dump_old_unsigned(writer, "person", entry->person);
    dump_old_end(writer);
}

void dump_old_monthend(dump_old_writer *writer) {
    const monthend_slice_t *slice = dump_old_slice(writer, MONTHEND_SLICE, sizeof(monthend_slice_t));
    size_t months;
    size_t classes;
    if (slice == NULL) return;
    months = dump_old_clamp(slice->n_months, MONTHEND_MONTHS_CAP);
    classes = dump_old_clamp(slice->n_classes, MONTHEND_CLASSES_CAP);
    for (size_t index = 0; index < months && dump_old_status(writer) == DUMP_OLD_OK; index++) print_month(writer, &slice->months[index]);
    print_marks(writer, slice);
    for (size_t index = 0; index < classes && dump_old_status(writer) == DUMP_OLD_OK; index++) print_class(writer, &slice->classes[index]);
    dump_old_begin(writer, "monthend.counts");
    dump_old_unsigned(writer, "months", slice->n_months);
    dump_old_unsigned(writer, "marks", slice->n_marks);
    dump_old_unsigned(writer, "classes", slice->n_classes);
    dump_old_unsigned(writer, "rejected", slice->n_rejected);
    dump_old_end(writer);
}
