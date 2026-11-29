#include "systems/club/money/sales/sales.h"

const sales_night_t *sales_night(const sales_slice_t *s, int32_t night) {
    (void)s;
    (void)night;
    return NULL;
}

size_t sales_nights_between(const sales_slice_t *s, int32_t from_night, int32_t to_night, const sales_night_t **out,
                            size_t cap) {
    (void)s;
    (void)from_night;
    (void)to_night;
    (void)out;
    (void)cap;
    return 0;
}

bool sales_night_final(const sales_slice_t *s, int32_t night) {
    (void)s;
    (void)night;
    return false;
}

bool sales_nights_full(const sales_slice_t *s) {
    (void)s;
    return false;
}

int64_t sales_taken_up_to(const sales_slice_t *s) {
    (void)s;
    return 0;
}

const sales_kept_t *sales_receipt(const sales_slice_t *s, uint32_t receipt) {
    (void)s;
    (void)receipt;
    return NULL;
}

size_t sales_open_receipts(const sales_slice_t *s, uint32_t *out, size_t cap) {
    (void)s;
    (void)out;
    (void)cap;
    return 0;
}

int32_t sales_frozen_up_to(const sales_slice_t *s) {
    (void)s;
    return 0;
}
