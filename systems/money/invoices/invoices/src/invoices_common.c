#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/invoices/invoices/src/invoices_glue.h"

bool invoices_sources_of(const ev_view *view, invoices_sources *reads) {
    reads->invoices = invoices_read_invoices(view);
    reads->ledger = invoices_read_ledger(view);
    reads->bank = invoices_read_bank(view);
    return reads->invoices != NULL && reads->ledger != NULL && reads->bank != NULL;
}

bool invoices_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

int64_t invoices_seconds(const ev_head *head) {
    if (!ev_time_known(head)) return 0;
    return head->time_us / INVOICES_US_PER_SECOND;
}

bool invoices_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t place = 0; place < count; place++) {
        if (byte[place] != 0u) return false;
    }
    return true;
}

bool invoices_day_ok(int32_t day) {
    return day == 0 || (day >= INVOICES_DAY_MIN && day <= INVOICES_DAY_MAX);
}

bool invoices_amount_ok(int32_t cents) {
    return cents >= -INVOICES_AMOUNT_MAX_CENTS && cents <= INVOICES_AMOUNT_MAX_CENTS;
}

bool invoices_split(const ev_view *view, const uint16_t *lengths, uint32_t count, invoices_texts *texts) {
    uint32_t tail_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    uint32_t place = 0;
    memset(texts, 0, sizeof *texts);
    if (count > INVOICES_TEXT_PARTS) return false;
    for (uint32_t part = 0; part < count; part++) {
        texts->part[part] = (ev_bytes){.bytes = tail == NULL ? NULL : tail + place, .len = lengths[part]};
        place += lengths[part];
        if (place > tail_bytes) return false;
    }
    if (place != tail_bytes || (tail == NULL && tail_bytes != 0u)) return false;
    texts->count = count;
    return true;
}

uint32_t invoices_need(const money_invoices_slice *slice, uint32_t invoice, uint8_t field, uint32_t length) {
    return length > money_invoices_text_capacity(slice, invoice, field) ? length : 0u;
}

uint32_t invoices_text_free(const money_invoices_slice *slice) {
    money_invoices_space space;
    if (!money_invoices_space_of(slice, &space)) return 0;
    return space.text_free;
}

static bool invoices_iban_held(const money_invoices_slice *slice, const char *iban, uint8_t length) {
    uint32_t held = slice->n_ibans < MONEY_INVOICES_IBANS_CAP ? slice->n_ibans : MONEY_INVOICES_IBANS_CAP;
    for (uint32_t entry = 0; entry < held; entry++) {
        const money_invoices_iban *known = &slice->ibans[entry];
        if (known->length == length && memcmp(known->iban, iban, length) == 0) return true;
    }
    return false;
}

bool invoices_iban_lost(const money_invoices_slice *slice, const char *iban, uint8_t length) {
    if (length == 0u || slice->n_ibans < MONEY_INVOICES_IBANS_CAP) return false;
    return !invoices_iban_held(slice, iban, length);
}

uint8_t invoices_request_status(const money_bank_bank *bank, uint32_t request) {
    return (uint8_t)money_bank_request_state(bank, request, NULL);
}

money_invoices_link invoices_link_of(const invoices_sources *reads, uint32_t invoice) {
    money_invoices_link link = {.request_status = MONEY_INVOICES_REQUEST_UNKNOWN, .entry_live = 0};
    const money_invoices_record *record = money_invoices_record_of(reads->invoices, invoice);
    const money_ledger_shared_record *entry;
    if (record == NULL) return link;
    if (record->paid_by == INVOICES_PAID_BY_REQUEST) link.request_status = invoices_request_status(reads->bank, record->paid_ref);
    if (record->paid_by != INVOICES_PAID_BY_LEDGER) return link;
    entry = money_ledger_shared_entry(reads->ledger, record->paid_ref);
    link.entry_live = entry != NULL && (entry->flags & LEDGER_SHARED_FLAG_VOIDED) == 0;
    return link;
}

bool invoices_request_active(const invoices_sources *reads, const money_invoices_record *record) {
    uint8_t status;
    if (record->paid_by != INVOICES_PAID_BY_REQUEST) return false;
    status = invoices_request_status(reads->bank, record->paid_ref);
    return status == MONEY_INVOICES_REQUEST_REQUESTED || status == MONEY_INVOICES_REQUEST_PAID;
}

uint32_t invoices_shown(uint32_t value, uint32_t most) {
    return value <= most ? value : 0u;
}
