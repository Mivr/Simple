#include <stdbool.h>
#include <stdint.h>

#include "systems/money/invoices/view_files/tests/view_files_model.h"

static const struct {
    uint8_t field;
    uint16_t bit;
} slots[] = {{1, 1}, {3, 2}, {6, 4}, {17, 8}, {18, 16}, {19, 32}, {20, 64}, {4, 128}};

bool fmodel_missing_text(const fmodel_world *world, uint32_t invoice, uint8_t field) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    for (size_t row = 0; row < sizeof slots / sizeof slots[0]; row++) {
        if (slots[row].field == field) return record != NULL && (record->text_missing & slots[row].bit) != 0;
    }
    return false;
}

uint8_t fmodel_request_status(const fmodel_world *world, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(world->bank, request);
    if (record == NULL) return 0;
    return record->status >= 1 && record->status <= 3 ? record->status : 0;
}

bool fmodel_entry_live(const fmodel_world *world, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(world->ledger, entry);
    return record != NULL && (record->flags & 16u) == 0;
}

uint8_t fmodel_pay_state(const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    money_invoices_link link = {0};
    if (record->paid_by == 1) link.request_status = fmodel_request_status(world, record->paid_ref);
    if (record->paid_by == 2) link.entry_live = fmodel_entry_live(world, record->paid_ref) ? 1 : 0;
    return money_invoices_pay_state(world->invoices, invoice, &link);
}

static void put_marked(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    fmodel_put(text, "not an invoice, marked by ");
    fmodel_put_person(text, world, record->decided_by);
    fmodel_put(text, " ");
    fmodel_put_time(text, record->decided_utc);
    fmodel_put(text, ": ");
    fmodel_put_or(text, fmodel_slot_text(world, invoice, 20), fmodel_missing_text(world, invoice, 20), "");
}

void fmodel_put_state(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint8_t state = money_invoices_state_of(world->invoices, invoice);
    static const char *const words[] = {"unknown", "waiting to be read", "read", "unreadable: ", "not an invoice: ", "skipped: "};
    if (state == INVOICES_NOT_INVOICE && record->verdict == 2) {
        put_marked(text, world, invoice);
        return;
    }
    fmodel_put(text, state >= 1 && state <= 5 ? words[state] : words[0]);
    if (state == INVOICES_UNREADABLE || state == INVOICES_NOT_INVOICE || state == INVOICES_SKIPPED) {
        fmodel_put_or(text, fmodel_slot_text(world, invoice, 19), fmodel_missing_text(world, invoice, 19), "");
    }
}

static bool put_live(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    uint8_t status = fmodel_request_status(world, record->paid_ref);
    if (record->paid_by == 1 && (status == 1 || status == 2)) {
        fmodel_put(text, status == 2 ? "paid by bank (request " : "payment requested (request ");
        fmodel_put_u64(text, record->paid_ref);
        fmodel_put(text, ")");
        return true;
    }
    if (record->paid_by == 2 && fmodel_entry_live(world, record->paid_ref)) {
        fmodel_put(text, "paid in cash (cash entry ");
        fmodel_put_u64(text, record->paid_ref);
        fmodel_put(text, ")");
        return true;
    }
    if (record->paid_by != 3) return false;
    fmodel_put(text, "paid elsewhere: ");
    fmodel_put_or(text, fmodel_slot_text(world, invoice, 20), fmodel_missing_text(world, invoice, 20), "");
    return true;
}

void fmodel_put_pay(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    if (fmodel_pay_state(world, invoice) == INVOICES_PAY_NOT_PAYABLE) {
        fmodel_put(text, "credit note, nothing to pay");
    } else if (put_live(text, world, invoice)) {
        return;
    } else if ((record->flags & 1u) != 0) {
        fmodel_put(text, "paid on the document");
    } else {
        fmodel_put(text, "unpaid");
        if (record->paid_by == 1) {
            fmodel_put(text, "; request ");
            fmodel_put_u64(text, record->paid_ref);
            fmodel_put(text, " was cancelled");
        }
        if (record->paid_by == 2) {
            fmodel_put(text, "; cash entry ");
            fmodel_put_u64(text, record->paid_ref);
            fmodel_put(text, " was voided");
        }
    }
}

void fmodel_put_due(fmodel_text *text, const fmodel_world *world, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(world->invoices, invoice);
    int32_t due = money_invoices_due_day(world->invoices, invoice);
    if (due == 0) {
        fmodel_put(text, "due unknown");
        return;
    }
    fmodel_put(text, "due ");
    fmodel_put_date(text, due);
    if (record->due_day == 0) fmodel_put(text, " (none printed)");
    if (world->today > due && fmodel_pay_state(world, invoice) == INVOICES_PAY_UNPAID) {
        fmodel_put(text, " (");
        fmodel_put_count(text, (uint64_t)((int64_t)world->today - due), "day overdue", "days overdue");
        fmodel_put(text, ")");
    }
}
