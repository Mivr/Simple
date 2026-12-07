#include "systems/money/books/monthend/monthend.h"
#include "tools/dump/new/money/src/dump_money_parts.h"

static bool mark_used(const void *item) {
    return ((const monthend_mark_row *)item)->month_day != 0;
}

static int mark_order(const void *left, const void *right) {
    const monthend_mark_row *first = left;
    const monthend_mark_row *second = right;
    int order = dump_money_order_signed(first->month_day, second->month_day);
    if (order == 0) order = dump_money_order_unsigned(first->item, second->item);
    if (order == 0) order = dump_money_order_unsigned(first->subject, second->subject);
    if (order == 0) order = dump_money_order_unsigned(first->report, second->report);
    return order;
}

static void figures(dump_new_writer *writer, const books_month_figures *held) {
    dump_new_signed(writer, "bank_net", held->bank_net_cents);
    dump_new_signed(writer, "cash_net", held->cash_net_cents);
    dump_new_signed(writer, "invoices_euro", held->invoices_euro_cents);
    dump_new_signed(writer, "receipts", held->receipts_cents);
    dump_new_signed(writer, "fiscal", held->fiscal_cents);
    dump_new_signed(writer, "undocumented", held->undocumented_cents);
    dump_new_signed(writer, "shift_pay", held->shift_pay_cents);
}

static void print_month(dump_new_writer *writer, const monthend_month_row *month) {
    dump_new_begin(writer, "monthend.month");
    dump_new_signed(writer, "month", month->month_day);
    dump_new_unsigned(writer, "state", month->state);
    dump_new_unsigned(writer, "closes", month->closes);
    dump_new_unsigned(writer, "reopens", month->reopens);
    dump_new_unsigned(writer, "closed_by", month->closed_by);
    dump_new_unsigned(writer, "reopened_by", month->reopened_by);
    dump_new_signed(writer, "closed", month->closed_utc);
    dump_new_signed(writer, "reopened", month->reopened_utc);
    figures(writer, &month->figures);
    dump_new_end(writer);
}

static void print_mark(dump_new_writer *writer, const monthend_mark_row *mark) {
    dump_new_begin(writer, "monthend.mark");
    dump_new_signed(writer, "month", mark->month_day);
    dump_new_unsigned(writer, "item", mark->item);
    dump_new_unsigned(writer, "subject", mark->subject);
    dump_new_unsigned(writer, "report", mark->report);
    dump_new_unsigned(writer, "action", mark->action);
    dump_new_unsigned(writer, "person", mark->person);
    dump_new_signed(writer, "decided", mark->decided_utc);
    dump_new_text(writer, "note", mark->note, sizeof mark->note);
    dump_new_end(writer);
}

static void print_marks(dump_new_writer *writer, const monthend_months *months) {
    size_t count = dump_money_clamp(months->n_marks, MONTHEND_MARKS_CAP);
    dump_money_walk walk = {months->marks, sizeof months->marks[0], count, mark_used, mark_order};
    const void *mark = dump_money_walk_next(&walk, NULL);
    while (mark != NULL && dump_new_status(writer) == DUMP_NEW_OK) {
        print_mark(writer, mark);
        mark = dump_money_walk_next(&walk, mark);
    }
}

static void print_class(dump_new_writer *writer, const monthend_class_row *entry) {
    dump_new_begin(writer, "monthend.class");
    dump_new_text(writer, "eik", entry->eik, sizeof entry->eik);
    dump_new_unsigned(writer, "class", entry->supplier_class);
    dump_new_unsigned(writer, "person", entry->person);
    dump_new_end(writer);
}

void dump_money_monthend(dump_new_writer *writer) {
    const monthend_months *months = dump_new_state_of(writer, "books.months", sizeof(monthend_months));
    size_t count;
    size_t classes;
    if (months == NULL) return;
    count = dump_money_clamp(months->n_months, MONTHEND_MONTHS_CAP);
    classes = dump_money_clamp(months->n_classes, MONTHEND_CLASSES_CAP);
    for (size_t index = 0; index < count && dump_new_status(writer) == DUMP_NEW_OK; index++) print_month(writer, &months->months[index]);
    print_marks(writer, months);
    for (size_t index = 0; index < classes && dump_new_status(writer) == DUMP_NEW_OK; index++) print_class(writer, &months->classes[index]);
    dump_new_begin(writer, "monthend.counts");
    dump_new_unsigned(writer, "months", months->n_months);
    dump_new_unsigned(writer, "marks", months->n_marks);
    dump_new_unsigned(writer, "classes", months->n_classes);
    dump_new_unsigned(writer, "rejected", months->n_rejected);
    dump_new_end(writer);
}
