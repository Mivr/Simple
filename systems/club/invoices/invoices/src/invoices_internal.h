#ifndef INVOICES_SRC_INTERNAL_H
#define INVOICES_SRC_INTERNAL_H

#include "systems/club/bank/payreq/payreq.h"
#include "systems/club/invoices/invoices/invoices.h"
#include "systems/club/notify/alerts/alerts.h"

enum {
    INVOICES_VALID = 0,
    INVOICES_NOTHING = 0xFE,
    INVOICES_NO_SLOT = 0xFF,
    INVOICES_SLOT_SUPPLIER = 0,
    INVOICES_SLOT_VAT_NO = 1,
    INVOICES_SLOT_NUMBER = 2,
    INVOICES_SLOT_PATH = 3,
    INVOICES_SLOT_DRIVE_ID = 4,
    INVOICES_SLOT_READER_NOTE = 5,
    INVOICES_SLOT_PERSON_NOTE = 6,
    INVOICES_FIELDS_ALL = 20,
    INVOICES_READ_SLICES = 5
};

typedef struct {
    const invoices_slice_t *slice;
    const invoices_texts_t *texts;
    const ledger_slice_t *ledger;
    const notify_slice_t *notify;
    invoices_requests_t requests;
} invoices_view_t;

const ev_type_t *invoices_row(uint16_t type_id);
bool invoices_zero(const void *bytes, size_t count);
size_t invoices_bounded_len(const char *text, size_t cap);
uint32_t invoices_used(const invoices_slice_t *slice);
uint16_t invoices_bit(uint8_t field);
bool invoices_day_ok(int32_t day);
bool invoices_amount_ok(int32_t cents);
bool invoices_view_bind(invoices_view_t *view, const void *const *slices);

bool invoices_printable(const char *text, size_t len);
bool invoices_code_format_ok(uint8_t field, const char *text, size_t len);
bool invoices_drive_id_ok(const char *text, size_t len);
core_str_t invoices_stored_code(const invoices_slice_t *slice, const invoices_record_t *record, uint8_t field);
uint16_t invoices_iban_find(const invoices_slice_t *slice, const char *text, size_t len);

uint8_t invoices_slot(uint8_t field);
uint32_t invoices_pool_free(const invoices_texts_t *texts);
const invoices_text_ref_t *invoices_ref(const invoices_texts_t *texts, uint32_t invoice, uint8_t field);
textparts_state_t invoices_ref_state(const invoices_text_ref_t *ref);
bool invoices_ref_complete(const invoices_text_ref_t *ref);

uint8_t invoices_request_status(const invoices_requests_t *requests, uint32_t request);
bool invoices_entry_live(const ledger_slice_t *ledger, uint32_t entry);
bool invoices_link_live(const invoices_record_t *record, const ledger_slice_t *ledger,
                        const invoices_requests_t *requests);
bool invoices_request_active(const invoices_record_t *record, const invoices_requests_t *requests);

bool invoices_notify_dates_hold(const invoices_slice_t *slice, uint32_t invoice, int32_t today);

void invoices_append(rx_emit_t *out, const ev_t *input, ev_t *event);
void invoices_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes);
void invoices_refuse(rx_emit_t *out, const ev_t *command, const invoices_rejected_t *rejected);
void invoices_refuse_invoice(rx_emit_t *out, const ev_t *command, uint32_t invoice, uint8_t reason);

void invoices_react_reading(const invoices_view_t *view, const ev_t *command, rx_emit_t *out);
void invoices_react_correct(const invoices_view_t *view, const ev_t *command, rx_emit_t *out);
void invoices_react_text(const invoices_view_t *view, const ev_t *command, rx_emit_t *out);
void invoices_react_payment(const invoices_view_t *view, const ev_t *command, rx_emit_t *out);
uint8_t invoices_reading_problem(const invoices_reading_t *reading);
uint8_t invoices_correct_problem(const invoices_reading_t *correction);
int64_t invoices_number(const invoices_reading_t *reading, uint8_t field);
invoices_reading_t invoices_record_reading(const invoices_record_t *record);
#endif
