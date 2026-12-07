#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_list/tests/view_list_model.h"

static const struct {
    uint8_t field;
    uint16_t bit;
} slots[] = {{1, 1}, {3, 2}, {6, 4}, {17, 8}, {18, 16}, {19, 32}, {20, 64}, {4, 128}};

bool model_missing_text(const model_world *world, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    for (size_t row = 0; row < sizeof slots / sizeof slots[0]; row++) {
        if (slots[row].field == field) return record != NULL && (record->text_missing & slots[row].bit) != 0;
    }
    return false;
}

uint8_t model_request_status(const model_world *world, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(world->bank, request);
    if (record == NULL) return 0;
    return record->status >= 1 && record->status <= 3 ? record->status : 0;
}

bool model_entry_live(const model_world *world, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(world->ledger, entry);
    return record != NULL && (record->flags & 16u) == 0;
}

uint8_t model_pay_state(const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    money_invoices_link link = {0};
    if (record->paid_by == 1) link.request_status = model_request_status(world, record->paid_ref);
    if (record->paid_by == 2) link.entry_live = model_entry_live(world, record->paid_ref) ? 1 : 0;
    return money_invoices_pay_state(world->invoices, invoice, &link);
}

static void put_marked(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    view_list_model_put(text, "not an invoice, marked by ");
    model_put_person(text, world, record->decided_by);
    view_list_model_put(text, " ");
    model_put_time(text, record->decided_utc);
    view_list_model_put(text, ": ");
    model_put_or(text, model_slot_text(world, invoice, 20), model_missing_text(world, invoice, 20), "");
}

void model_put_state(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint8_t state = money_invoices_state_of(world->invoices, invoice);
    static const char *const words[] = {"unknown", "waiting to be read", "read", "unreadable: ", "not an invoice: ", "skipped: "};
    if (state == INVOICES_NOT_INVOICE && record->verdict == 2) {
        put_marked(text, world, invoice);
        return;
    }
    view_list_model_put(text, state >= 1 && state <= 5 ? words[state] : words[0]);
    if (state == INVOICES_UNREADABLE || state == INVOICES_NOT_INVOICE || state == INVOICES_SKIPPED) {
        model_put_or(text, model_slot_text(world, invoice, 19), model_missing_text(world, invoice, 19), "");
    }
}

static bool put_live(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint8_t status = model_request_status(world, record->paid_ref);
    if (record->paid_by == 1 && (status == 1 || status == 2)) {
        view_list_model_put(text, status == 2 ? "paid by bank (request " : "payment requested (request ");
        model_put_u64(text, record->paid_ref);
        view_list_model_put(text, ")");
        return true;
    }
    if (record->paid_by == 2 && model_entry_live(world, record->paid_ref)) {
        view_list_model_put(text, "paid in cash (cash entry ");
        model_put_u64(text, record->paid_ref);
        view_list_model_put(text, ")");
        return true;
    }
    if (record->paid_by != 3) return false;
    view_list_model_put(text, "paid elsewhere: ");
    model_put_or(text, model_slot_text(world, invoice, 20), model_missing_text(world, invoice, 20), "");
    return true;
}

void model_put_pay(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (model_pay_state(world, invoice) == INVOICES_PAY_NOT_PAYABLE) {
        view_list_model_put(text, "credit note, nothing to pay");
    } else if (put_live(text, world, invoice)) {
        return;
    } else if ((record->flags & 1u) != 0) {
        view_list_model_put(text, "paid on the document");
    } else {
        view_list_model_put(text, "unpaid");
        if (record->paid_by == 1) {
            view_list_model_put(text, "; request ");
            model_put_u64(text, record->paid_ref);
            view_list_model_put(text, " was cancelled");
        }
        if (record->paid_by == 2) {
            view_list_model_put(text, "; cash entry ");
            model_put_u64(text, record->paid_ref);
            view_list_model_put(text, " was voided");
        }
    }
}

void model_put_due(model_text *text, const model_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    int32_t due = money_invoices_due_day(world->invoices, invoice);
    if (due == 0) {
        view_list_model_put(text, "due unknown");
        return;
    }
    view_list_model_put(text, "due ");
    model_put_date(text, due);
    if (record->due_day == 0) view_list_model_put(text, " (none printed)");
    if (world->today > due && model_pay_state(world, invoice) == INVOICES_PAY_UNPAID) {
        view_list_model_put(text, " (");
        model_put_count(text, (uint64_t)((int64_t)world->today - due), "day overdue", "days overdue");
        view_list_model_put(text, ")");
    }
}
