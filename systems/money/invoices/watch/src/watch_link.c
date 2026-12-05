#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/watch/src/watch_inner.h"

static uint8_t request_status(const money_bank_bank *bank, uint32_t request) {
    int32_t paid_day = 0;
    switch (money_bank_request_state(bank, request, &paid_day)) {
    case MONEY_BANK_REQUESTED: return MONEY_INVOICES_REQUEST_REQUESTED;
    case MONEY_BANK_PAID: return MONEY_INVOICES_REQUEST_PAID;
    case MONEY_BANK_CANCELLED: return MONEY_INVOICES_REQUEST_CANCELLED;
    default: return MONEY_INVOICES_REQUEST_UNKNOWN;
    }
}

static bool entry_live(const money_ledger_shared_ledger *ledger, uint32_t entry) {
    const money_ledger_shared_record *record = money_ledger_shared_entry(ledger, entry);
    return record != NULL && (record->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
}

static money_invoices_link link_of(const watch_scene *scene, const money_invoices_record *record) {
    money_invoices_link link;
    memset(&link, 0, sizeof link);
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = request_status(scene->bank, record->paid_ref);
    if (record->paid_by == INVOICES_PAID_BY_LEDGER && entry_live(scene->ledger, record->paid_ref)) link.entry_live = 1;
    return link;
}

bool watch_unpaid(const watch_scene *scene, uint32_t invoice) {
    const money_invoices_record *record = money_invoices_record_of(scene->invoices, invoice);
    money_invoices_link link;
    if (record == NULL || !watch_free(scene->raises, invoice)) return false;
    link = link_of(scene, record);
    return money_invoices_should_notify(scene->invoices, invoice, scene->today, &link);
}
