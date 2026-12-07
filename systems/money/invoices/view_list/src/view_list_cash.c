#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/src/view_list_glue.h"

typedef struct view_list_search {
    int64_t euro_cents;
    int64_t issued_day;
    int64_t first_night;
    int64_t last_night;
} view_list_search;

static bool view_list_linked_to(const money_invoices_record *record, uint32_t entry) {
    return record->paid_by == INVOICES_PAID_BY_LEDGER && record->paid_ref == entry;
}

static void view_list_put_ids(rows *builder, const view_list_subject *subject, uint32_t entry) {
    bool first = true;
    uint32_t count = money_invoices_count(subject->world.invoices);
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (!view_list_linked_to(money_invoices_record_of(subject->world.invoices, invoice), entry)) continue;
        if (!first) rows_literal(builder, ", ");
        invoices_lines_put_id(builder, invoice);
        first = false;
    }
}

int64_t view_list_linked_euro(const view_list_subject *subject, uint32_t entry) {
    int64_t sum = 0;
    uint32_t count = money_invoices_count(subject->world.invoices);
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (view_list_linked_to(money_invoices_record_of(subject->world.invoices, invoice), entry)) {
            sum = invoices_lines_add(sum, money_invoices_gross_cents(subject->world.invoices, invoice));
        }
    }
    return sum;
}

static void view_list_put_entry_money(rows *builder, const money_ledger_shared_record *record) {
    rows_literal(builder, record->direction == LEDGER_SHARED_OUT ? "out " : "in ");
    invoices_lines_put_euro(builder, record->amount_cents);
    rows_literal(builder, " on ");
    invoices_lines_put_date(builder, record->night);
}

void view_list_put_cash_entry(rows *builder, const view_list_subject *subject, uint32_t entry, bool show_voided) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->world.ledger, entry);
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    rows_literal(builder, "Cash entry ");
    invoices_lines_put_id(builder, entry);
    if (record == NULL) {
        rows_literal(builder, ": not in the cash ledger.\n");
        return;
    }
    rows_literal(builder, ": ");
    view_list_put_entry_money(builder, record);
    rows_literal(builder, " | ");
    invoices_lines_put_user(builder, money_ledger_shared_counterparty(subject->world.ledger, entry));
    if (show_voided && (record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) rows_literal(builder, " | VOIDED");
    rows_literal(builder, "; it pays invoices ");
    view_list_put_ids(builder, subject, entry);
    rows_literal(builder, ".\n");
}

void view_list_put_entry_check(rows *builder, const view_list_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->world.ledger, entry);
    int64_t sum = view_list_linked_euro(subject, entry);
    view_list_put_cash_entry(builder, subject, entry, false);
    if (record == NULL || sum == record->amount_cents) return;
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    rows_literal(builder, "Warning: cash entry ");
    invoices_lines_put_id(builder, entry);
    rows_literal(builder, " is ");
    invoices_lines_put_euro(builder, record->amount_cents);
    rows_literal(builder, " but the invoices linked to it come to ");
    invoices_lines_put_euro(builder, sum);
    rows_literal(builder, ".\n");
}

static bool view_list_search_for(const view_list_subject *subject, uint32_t invoice, view_list_search *search) {
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    int64_t euro = money_invoices_gross_cents(subject->world.invoices, invoice);
    int64_t last;
    if (record == NULL || euro <= 0 || record->issued_day == 0) return false;
    last = record->due_day != 0 ? record->due_day : record->issued_day;
    *search = (view_list_search){.euro_cents = euro, .issued_day = record->issued_day,
                                 .first_night = (int64_t)record->issued_day - VIEW_LIST_CASH_DAYS_BEFORE,
                                 .last_night = last + VIEW_LIST_CASH_DAYS_AFTER};
    return true;
}

static bool view_list_entry_linked(const view_list_subject *subject, uint32_t entry) {
    uint32_t count = money_invoices_count(subject->world.invoices);
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (view_list_linked_to(money_invoices_record_of(subject->world.invoices, invoice), entry)) return true;
    }
    return false;
}

static bool view_list_cash_matches(const view_list_subject *subject, const view_list_search *search, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->world.ledger, entry);
    if (record == NULL || (record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return false;
    if (record->direction != LEDGER_SHARED_OUT || record->kind != LEDGER_SHARED_KIND_EXPENSE) return false;
    if ((int64_t)record->amount_cents != search->euro_cents) return false;
    if (record->night < search->first_night || record->night > search->last_night) return false;
    return !view_list_entry_linked(subject, entry);
}

static int64_t view_list_distance(const view_list_subject *subject, const view_list_search *search, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->world.ledger, entry);
    int64_t gap = record == NULL ? 0 : (int64_t)record->night - search->issued_day;
    return gap < 0 ? -gap : gap;
}

typedef struct view_list_nearest {
    uint32_t entries[VIEW_LIST_CANDIDATES];
    size_t written;
} view_list_nearest;

static void view_list_insert(const view_list_subject *subject, const view_list_search *search, view_list_nearest *nearest,
                             uint32_t entry) {
    int64_t gap = view_list_distance(subject, search, entry);
    size_t place = 0;
    size_t last = nearest->written < VIEW_LIST_CANDIDATES ? nearest->written : VIEW_LIST_CANDIDATES - 1u;
    while (place < nearest->written && view_list_distance(subject, search, nearest->entries[place]) <= gap) place++;
    if (place >= VIEW_LIST_CANDIDATES) return;
    while (last > place) {
        nearest->entries[last] = nearest->entries[last - 1u];
        last--;
    }
    nearest->entries[place] = entry;
    if (nearest->written < VIEW_LIST_CANDIDATES) nearest->written++;
}

static view_list_nearest view_list_candidates(const view_list_subject *subject, uint32_t invoice) {
    view_list_search search;
    view_list_nearest nearest = {.written = 0};
    if (!view_list_search_for(subject, invoice, &search)) return nearest;
    for (uint32_t entry = 1; entry <= LEDGER_SHARED_ENTRIES_CAP && money_ledger_shared_entry(subject->world.ledger, entry) != NULL; entry++) {
        if (view_list_cash_matches(subject, &search, entry)) view_list_insert(subject, &search, &nearest, entry);
    }
    return nearest;
}

static void view_list_put_candidate(rows *builder, const view_list_subject *subject, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(subject->world.ledger, entry);
    rows_literal(builder, "entry ");
    invoices_lines_put_id(builder, entry);
    if (record == NULL) return;
    rows_literal(builder, " (");
    view_list_put_entry_money(builder, record);
    rows_literal(builder, ", ");
    invoices_lines_put_user(builder, money_ledger_shared_counterparty(subject->world.ledger, entry));
    rows_literal(builder, ")");
}

void view_list_put_cash_candidates(rows *builder, const view_list_subject *subject, uint32_t invoice) {
    view_list_nearest nearest = view_list_candidates(subject, invoice);
    rows_begin(builder, INVOICES_LINES_SHAPE_LINE);
    if (nearest.written == 0) {
        rows_literal(builder, "No cash entry of ");
        invoices_lines_put_euro(builder, money_invoices_gross_cents(subject->world.invoices, invoice));
        rows_literal(builder, " found near the invoice date.\n");
        return;
    }
    rows_literal(builder, "Possible cash entries: ");
    for (size_t position = 0; position < nearest.written; position++) {
        if (position > 0) rows_literal(builder, ", ");
        view_list_put_candidate(builder, subject, nearest.entries[position]);
    }
    rows_literal(builder, "\n");
}
