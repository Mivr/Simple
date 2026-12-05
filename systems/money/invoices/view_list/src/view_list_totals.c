#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/euro/euro.h"
#include "systems/money/invoices/view_list/src/view_list_glue.h"

static view_list_group *view_list_group_of(const view_list_subject *subject, view_list_totals *totals, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    view_list_group *groups = subject->scratch->groups;
    for (uint32_t position = 0; position < totals->groups; position++) {
        const money_invoices_record *first = money_invoices_record_of(subject->world.invoices, groups[position].first);
        if (first->iban == record->iban && memcmp(first->eik, record->eik, sizeof record->eik) == 0) return &groups[position];
    }
    if (totals->groups >= VIEW_LIST_GROUPS_CAP) return NULL;
    groups[totals->groups] = (view_list_group){.first = invoice};
    return &groups[totals->groups++];
}

static void view_list_add_to_group(const view_list_subject *subject, view_list_totals *totals, uint32_t invoice, int64_t euro) {
    view_list_group *group = view_list_group_of(subject, totals, invoice);
    if (group == NULL) return;
    group->invoices++;
    group->euro_cents = invoices_lines_add(group->euro_cents, euro);
    if (invoices_lines_pay_state(&subject->world, invoice) == INVOICES_PAY_REQUESTED) group->requested++;
}

static void view_list_count_unpaid(const view_list_subject *subject, view_list_totals *totals, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    uint32_t twin = money_invoices_twin(subject->world.invoices, invoice);
    int64_t euro = 0;
    if (!euro_from_cents(record->gross_cents, record->currency, &euro)) {
        totals->other++;
        return;
    }
    if (twin != 0 && twin < invoice) {
        totals->duplicates++;
        return;
    }
    totals->euro_cents = invoices_lines_add(totals->euro_cents, euro);
    totals->invoices++;
    view_list_add_to_group(subject, totals, invoice, euro);
}

static void view_list_count_paid(const view_list_subject *subject, view_list_totals *totals, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(subject->world.invoices, invoice);
    int64_t euro = 0;
    if (!euro_from_cents(record->gross_cents, record->currency, &euro)) return;
    totals->euro_cents = invoices_lines_add(totals->euro_cents, euro);
    totals->invoices++;
}

view_list_totals view_list_gather(const view_list_subject *subject, const view_list_filter *filter) {
    view_list_totals totals = {0};
    uint32_t count = money_invoices_count(subject->world.invoices);
    memset(subject->scratch, 0, sizeof *subject->scratch);
    for (uint32_t invoice = 1; invoice <= count; invoice++) {
        if (!view_list_matches(subject, filter, invoice)) continue;
        totals.matched++;
        if (filter->status == INVOICES_LIST_UNPAID) view_list_count_unpaid(subject, &totals, invoice);
        if (filter->status == INVOICES_LIST_PAID) view_list_count_paid(subject, &totals, invoice);
    }
    totals.status = totals.matched == 0 ? 0 : filter->status;
    return totals;
}

static void view_list_put_group(rows *builder, const view_list_subject *subject, const view_list_group *group) {
    invoices_lines_put_or(builder, invoices_lines_text(&subject->world, group->first, INVOICES_FIELD_SUPPLIER), false, "(supplier not read)");
    rows_literal(builder, " | EIK ");
    invoices_lines_put_or(builder, money_invoices_code(subject->world.invoices, group->first, INVOICES_FIELD_EIK), false, "none");
    rows_literal(builder, " | IBAN ");
    invoices_lines_put_or(builder, money_invoices_code(subject->world.invoices, group->first, INVOICES_FIELD_IBAN), false, "none");
    rows_literal(builder, " | ");
    invoices_lines_put_count(builder, group->invoices, "invoice", "invoices");
    rows_literal(builder, " | ");
    invoices_lines_put_euro(builder, group->euro_cents);
    if (group->requested > 0) {
        rows_literal(builder, " | ");
        invoices_lines_put_count(builder, group->requested, "payment requested", "payments requested");
    }
    rows_literal(builder, "\n");
}

static void view_list_put_unpaid_total(rows *builder, const view_list_totals *totals) {
    rows_literal(builder, "Total unpaid: ");
    invoices_lines_put_euro(builder, totals->euro_cents);
    rows_literal(builder, " in ");
    invoices_lines_put_count(builder, totals->invoices, "invoice", "invoices");
    if (totals->other > 0) {
        rows_literal(builder, "; ");
        invoices_lines_put_number(builder, totals->other);
        rows_literal(builder, " in other currencies not summed");
    }
    if (totals->duplicates > 0) {
        rows_literal(builder, "; ");
        invoices_lines_put_count(builder, totals->duplicates, "possible duplicate not summed", "possible duplicates not summed");
    }
    rows_literal(builder, ".\n");
}

static void view_list_put_unpaid(rows *builder, const view_list_subject *subject, const view_list_totals *totals) {
    rows_literal(builder, "To pay, by supplier and IBAN (");
    invoices_lines_put_count(builder, totals->groups, "group", "groups");
    rows_literal(builder, "):\n");
    for (uint32_t position = 0; position < totals->groups && position < VIEW_LIST_GROUPS_SHOWN; position++) {
        view_list_put_group(builder, subject, &subject->scratch->groups[position]);
    }
    if (totals->groups > VIEW_LIST_GROUPS_SHOWN) {
        invoices_lines_put_count(builder, totals->groups - VIEW_LIST_GROUPS_SHOWN, "more group not shown.", "more groups not shown.");
        rows_literal(builder, "\n");
    }
    view_list_put_unpaid_total(builder, totals);
}

void view_list_put_totals(rows *builder, const view_list_subject *subject, const view_list_totals *totals) {
    if (totals->status == INVOICES_LIST_UNPAID) {
        rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
        view_list_put_unpaid(builder, subject, totals);
        return;
    }
    if (totals->status != INVOICES_LIST_PAID) return;
    rows_begin(builder, INVOICES_LINES_SHAPE_HEAD);
    rows_literal(builder, "Total paid: ");
    invoices_lines_put_euro(builder, totals->euro_cents);
    rows_literal(builder, " in ");
    invoices_lines_put_count(builder, totals->invoices, "invoice", "invoices");
    rows_literal(builder, ".\n");
}
