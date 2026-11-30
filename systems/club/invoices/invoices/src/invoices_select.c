#include "systems/club/invoices/invoices/invoices.h"

static core_str_t invoices_nothing(void) {
    core_str_t empty = {NULL, 0};
    return empty;
}

const invoices_record_t *invoices_record(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return NULL;
}

bool invoices_exists(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return false;
}

uint32_t invoices_by_checksum(const invoices_slice_t *slice, const uint8_t checksum[INVOICES_CHECKSUM_BYTES]) {
    (void)slice;
    (void)checksum;
    return 0;
}

uint8_t invoices_state(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return 0;
}

int64_t invoices_gross_cents(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return 0;
}

core_str_t invoices_iban(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return invoices_nothing();
}

core_str_t invoices_code(const invoices_slice_t *slice, uint32_t invoice, uint8_t field) {
    (void)slice;
    (void)invoice;
    (void)field;
    return invoices_nothing();
}

int32_t invoices_date(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return 0;
}

int32_t invoices_due_day(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return 0;
}

int32_t invoices_found_day(const invoices_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return 0;
}

uint8_t invoices_pay_state(const invoices_slice_t *slice, const ledger_slice_t *ledger, const invoices_requests_t *requests,
                           uint32_t invoice) {
    (void)slice;
    (void)ledger;
    (void)requests;
    (void)invoice;
    return INVOICES_PAY_NOT_PAYABLE;
}

uint32_t invoices_twin(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    (void)slice;
    (void)texts;
    (void)invoice;
    return 0;
}

uint16_t invoices_check_fields(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    (void)slice;
    (void)texts;
    (void)invoice;
    return 0;
}

uint32_t invoices_problems(const invoices_slice_t *slice, const invoices_texts_t *texts, uint32_t invoice) {
    (void)slice;
    (void)texts;
    (void)invoice;
    return 0;
}

bool invoices_should_notify(const invoices_slice_t *slice, const invoices_texts_t *texts, const ledger_slice_t *ledger,
                            const invoices_requests_t *requests, uint32_t invoice, int32_t today) {
    (void)slice;
    (void)texts;
    (void)ledger;
    (void)requests;
    (void)invoice;
    (void)today;
    return false;
}
