#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/view_list/tests/view_list_model.h"

static const char *const kinds[] = {"", "invoice", "credit_note", "debit_note", "proforma"};
static const char *const methods[] = {"", "bank_transfer", "card", "cash", "other"};

static bool put_word(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    core_str_t word = model_slot_text(world, invoice, field);
    model_put_or(text, word, model_missing_text(world, invoice, field), "");
    return word.len > 0 || model_missing_text(world, invoice, field);
}

static bool put_code_value(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    core_str_t code = money_invoices_code(world->invoices, invoice, field);
    bool missing = field == 4 && model_missing_text(world, invoice, 4);
    model_put_or(text, code, missing, "");
    return code.len > 0 || missing;
}

static bool put_day_value(model_text *text, const money_invoices_record *record, uint8_t field) {
    const int32_t days[3] = {record->issued_day, record->tax_day, record->due_day};
    if (days[field - 7u] != 0) model_put_date(text, days[field - 7u]);
    return days[field - 7u] != 0;
}

static bool put_cents_value(model_text *text, const money_invoices_record *record, uint8_t field) {
    const int32_t cents[3] = {record->net_cents, record->vat_cents, record->gross_cents};
    if (cents[field - 10u] != 0) model_put_amount(text, cents[field - 10u], record->currency, field == 12);
    return cents[field - 10u] != 0;
}

static bool put_text_value(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    if (field == 1 || field == 3 || field == 6) return put_word(text, world, invoice, field);
    return put_code_value(text, world, invoice, field);
}

static bool put_value(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (field <= 6) return put_text_value(text, world, invoice, field);
    if (field <= 9) return put_day_value(text, record, field);
    return put_cents_value(text, record, field);
}

static const char *rest_name(const money_invoices_record *record, uint8_t field) {
    if (field == 14 && record->method >= 1 && record->method <= 4) return methods[record->method];
    if (field == 15 && record->kind >= 1 && record->kind <= 4) return kinds[record->kind];
    return "";
}

static bool put_rest(model_text *text, const money_invoices_record *record, uint8_t field) {
    const char *name = rest_name(record, field);
    if (field == 13 && record->currency != 0) {
        model_put_currency(text, record->currency);
        return true;
    }
    if (field == 16) {
        view_list_model_put(text, (record->flags & 1u) != 0 ? "yes" : "no");
        return true;
    }
    view_list_model_put(text, name);
    return name[0] != 0;
}

static bool put_any(model_text *text, const model_world *world, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (field <= 12) return put_value(text, world, invoice, field);
    return put_rest(text, record, field);
}

void model_put_field_lines(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    for (uint8_t field = 1; field <= 16u; field++) {
        uint16_t bit = (uint16_t)(1u << (field - 1u));
        size_t before;
        view_list_model_put_str(text, model_field_name(field));
        view_list_model_put(text, ": ");
        before = text->len;
        if (!put_any(text, world, invoice, field)) {
            text->len = before;
            view_list_model_put(text, "not read");
        }
        if ((record->corrected & bit) == 0 && record->confidence[field - 1u] > 0) {
            view_list_model_put(text, " (confidence ");
            model_put_u64(text, record->confidence[field - 1u]);
            view_list_model_put(text, "%)");
        }
        view_list_model_put(text, (record->review & bit) != 0 ? " NEEDS CHECK" : ((record->corrected & bit) != 0 ? " (corrected)" : ""));
        view_list_model_put(text, "\n");
    }
}

static bool linked(const money_invoices_record *record, uint32_t entry) {
    return record->paid_by == INVOICES_PAID_BY_LEDGER && record->paid_ref == entry;
}

int64_t model_linked_euro(const model_world *world, uint32_t entry) {
    int64_t sum = 0;
    for (uint32_t invoice = 1; invoice <= money_invoices_count(world->invoices); invoice++) {
        if (linked(money_invoices_record_of(world->invoices, invoice), entry)) sum += money_invoices_gross_cents(world->invoices, invoice);
    }
    return sum;
}

void model_put_cash_entry(model_text *text, const model_world *world, uint32_t entry, bool show_voided) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(world->ledger, entry);
    bool first = true;
    view_list_model_put(text, "Cash entry ");
    model_put_u64(text, entry);
    if (record == NULL) {
        view_list_model_put(text, ": not in the cash ledger.\n");
        return;
    }
    view_list_model_put(text, record->direction == LEDGER_SHARED_OUT ? ": out " : ": in ");
    model_put_euro(text, record->amount_cents);
    view_list_model_put(text, " on ");
    model_put_date(text, record->night);
    view_list_model_put(text, " | ");
    view_list_model_put_str(text, money_ledger_shared_counterparty(world->ledger, entry));
    if (show_voided && (record->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) view_list_model_put(text, " | VOIDED");
    view_list_model_put(text, "; it pays invoices ");
    for (uint32_t invoice = 1; invoice <= money_invoices_count(world->invoices); invoice++) {
        if (!linked(money_invoices_record_of(world->invoices, invoice), entry)) continue;
        if (!first) view_list_model_put(text, ", ");
        model_put_u64(text, invoice);
        first = false;
    }
    view_list_model_put(text, ".\n");
}

static bool taken(const model_world *world, uint32_t entry) {
    for (uint32_t invoice = 1; invoice <= money_invoices_count(world->invoices); invoice++) {
        if (linked(money_invoices_record_of(world->invoices, invoice), entry)) return true;
    }
    return false;
}

static bool candidate(const model_world *world, uint32_t invoice, uint32_t entry) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    const money_ledger_shared_record *line = money_ledger_shared_entry(world->ledger, entry);
    int64_t last = (int64_t)(record->due_day != 0 ? record->due_day : record->issued_day) + 7;
    if (line == NULL || (line->flags & LEDGER_SHARED_FLAG_VOIDED) != 0) return false;
    if (line->direction != LEDGER_SHARED_OUT || line->kind != LEDGER_SHARED_KIND_EXPENSE) return false;
    if (line->amount_cents != money_invoices_gross_cents(world->invoices, invoice)) return false;
    if (line->night < (int64_t)record->issued_day - 2 || line->night > last) return false;
    return !taken(world, entry);
}

static int64_t gap_of(const model_world *world, uint32_t invoice, uint32_t entry) {
    int64_t gap = (int64_t)money_ledger_shared_entry(world->ledger, entry)->night -
                  money_invoices_record_of(world->invoices, invoice)->issued_day;
    return gap < 0 ? -gap : gap;
}

static size_t insert_nearest(const model_world *world, uint32_t invoice, uint32_t *found, size_t count) {
    uint32_t entry = found[count];
    size_t place = 0;
    while (place < count && gap_of(world, invoice, found[place]) <= gap_of(world, invoice, entry)) place++;
    if (place >= 5u) return count;
    memmove(&found[place + 1u], &found[place], (count < 5u ? count - place : 4u - place) * sizeof found[0]);
    found[place] = entry;
    return count < 5u ? count + 1u : count;
}

static size_t nearest(const model_world *world, uint32_t invoice, uint32_t *found) {
    size_t count = 0;
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (money_invoices_gross_cents(world->invoices, invoice) <= 0 || record->issued_day == 0) return 0;
    for (uint32_t entry = 1; entry <= 6144u && money_ledger_shared_entry(world->ledger, entry) != NULL; entry++) {
        if (candidate(world, invoice, entry)) {
            found[count] = entry;
            count = insert_nearest(world, invoice, found, count);
        }
    }
    return count;
}

void model_put_cash_candidates(model_text *text, const model_world *world, uint32_t invoice) {
    uint32_t found[6] = {0};
    size_t count = nearest(world, invoice, found);
    if (count == 0) {
        view_list_model_put(text, "No cash entry of ");
        model_put_euro(text, money_invoices_gross_cents(world->invoices, invoice));
        view_list_model_put(text, " found near the invoice date.\n");
        return;
    }
    view_list_model_put(text, "Possible cash entries: ");
    for (size_t position = 0; position < count; position++) {
        const money_ledger_shared_record *line = money_ledger_shared_entry(world->ledger, found[position]);
        view_list_model_put(text, position > 0 ? ", entry " : "entry ");
        model_put_u64(text, found[position]);
        view_list_model_put(text, " (");
        view_list_model_put(text, line->direction == LEDGER_SHARED_OUT ? "out " : "in ");
        model_put_euro(text, line->amount_cents);
        view_list_model_put(text, " on ");
        model_put_date(text, line->night);
        view_list_model_put(text, ", ");
        view_list_model_put_str(text, money_ledger_shared_counterparty(world->ledger, found[position]));
        view_list_model_put(text, ")");
    }
    view_list_model_put(text, "\n");
}
