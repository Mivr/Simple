#include "systems/club/invoices/invoices/invoices.h"

static size_t invoices_none(size_t *matched) {
    if (matched != NULL) *matched = 0;
    return 0;
}

size_t invoices_waiting(const invoices_slice_t *slice, bool include_unreadable, size_t skip, uint32_t *out, size_t cap,
                        size_t *matched) {
    (void)slice;
    (void)include_unreadable;
    (void)skip;
    (void)out;
    (void)cap;
    return invoices_none(matched);
}

size_t invoices_list(const invoices_slice_t *slice, const invoices_texts_t *texts, const ledger_slice_t *ledger,
                     const invoices_requests_t *requests, const invoices_filter_t *filter, size_t skip, uint32_t *out,
                     size_t cap, size_t *matched) {
    (void)slice;
    (void)texts;
    (void)ledger;
    (void)requests;
    (void)filter;
    (void)skip;
    (void)out;
    (void)cap;
    return invoices_none(matched);
}

size_t invoices_of_request(const invoices_slice_t *slice, uint32_t request, uint32_t *out, size_t cap) {
    (void)slice;
    (void)request;
    (void)out;
    (void)cap;
    return 0;
}

size_t invoices_of_ledger_entry(const invoices_slice_t *slice, uint32_t entry, uint32_t *out, size_t cap) {
    (void)slice;
    (void)entry;
    (void)out;
    (void)cap;
    return 0;
}

size_t invoices_cash_candidates(const invoices_slice_t *slice, const ledger_slice_t *ledger, uint32_t invoice,
                                uint32_t *entries, size_t cap) {
    (void)slice;
    (void)ledger;
    (void)invoice;
    (void)entries;
    (void)cap;
    return 0;
}

core_str_t invoices_text(const invoices_texts_t *texts, uint32_t invoice, uint8_t field) {
    core_str_t empty = {NULL, 0};
    (void)texts;
    (void)invoice;
    (void)field;
    return empty;
}

bool invoices_text_waiting(const invoices_texts_t *texts, uint32_t invoice, uint8_t field) {
    (void)texts;
    (void)invoice;
    (void)field;
    return false;
}

bool invoices_space(const invoices_slice_t *slice, const invoices_texts_t *texts, invoices_space_t *out) {
    (void)slice;
    (void)texts;
    (void)out;
    return false;
}
