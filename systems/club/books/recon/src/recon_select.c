#include "systems/club/books/recon/recon.h"

const recon_match_t *recon_match(const recon_slice_t *slice, uint32_t match) {
    (void)slice;
    (void)match;
    return NULL;
}

size_t recon_members(const recon_slice_t *slice, uint32_t match, const recon_member_rec_t **out, size_t cap) {
    (void)slice;
    (void)match;
    (void)out;
    (void)cap;
    return 0;
}

int64_t recon_line_allocated(const recon_slice_t *slice, uint32_t line) {
    (void)slice;
    (void)line;
    return 0;
}

int64_t recon_cash_allocated(const recon_slice_t *slice, uint32_t entry) {
    (void)slice;
    (void)entry;
    return 0;
}

int64_t recon_invoice_allocated(const recon_slice_t *slice, uint32_t invoice) {
    (void)slice;
    (void)invoice;
    return 0;
}

int64_t recon_request_allocated(const recon_slice_t *slice, uint32_t request) {
    (void)slice;
    (void)request;
    return 0;
}

size_t recon_matches_of(const recon_slice_t *slice, uint8_t kind, uint32_t ref, uint32_t *out, size_t cap) {
    (void)slice;
    (void)kind;
    (void)ref;
    (void)out;
    (void)cap;
    return 0;
}

uint32_t recon_month_unbalanced(const recon_slice_t *slice, int32_t month_day) {
    (void)slice;
    (void)month_day;
    return 0;
}
