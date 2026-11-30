#include "systems/club/bank/cardpay/cardpay.h"

void cardpay_fold(void *slice, const ev_t *event) {
    (void)slice;
    (void)event;
}

void cardpay_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    (void)slices;
    (void)event;
    (void)out;
}

bool cardpay_counted(const cardpay_sale_t *sale) {
    (void)sale;
    return false;
}

core_str_t cardpay_status_name(uint8_t status) {
    core_str_t empty = {0};
    (void)status;
    return empty;
}

const cardpay_night_t *cardpay_night(const cardpay_slice_t *cardpay, int32_t night) {
    (void)cardpay;
    (void)night;
    return NULL;
}

size_t cardpay_nights_between(const cardpay_slice_t *cardpay, int32_t from_night, int32_t to_night,
                              const cardpay_night_t **out, size_t cap) {
    (void)cardpay;
    (void)from_night;
    (void)to_night;
    (void)out;
    (void)cap;
    return 0;
}

bool cardpay_night_final(const cardpay_slice_t *cardpay, int32_t night) {
    (void)cardpay;
    (void)night;
    return false;
}

bool cardpay_nights_full(const cardpay_slice_t *cardpay) {
    (void)cardpay;
    return false;
}

int64_t cardpay_taken_up_to(const cardpay_slice_t *cardpay) {
    (void)cardpay;
    return 0;
}

int64_t cardpay_newest_utc(const cardpay_slice_t *cardpay) {
    (void)cardpay;
    return 0;
}

int32_t cardpay_frozen_up_to(const cardpay_slice_t *cardpay) {
    (void)cardpay;
    return 0;
}

const cardpay_sale_t *cardpay_sale(const cardpay_slice_t *cardpay, const uint8_t sale_id[CLUB_ID_BYTES]) {
    (void)cardpay;
    (void)sale_id;
    return NULL;
}

size_t cardpay_night_sales(const cardpay_slice_t *cardpay, int32_t night, const cardpay_sale_t **out, size_t cap) {
    (void)cardpay;
    (void)night;
    (void)out;
    (void)cap;
    return 0;
}

bool cardpay_match_night(const cardpay_slice_t *cardpay, const sales_slice_t *sales, int32_t night,
                         cardpay_match_t *out) {
    (void)cardpay;
    (void)sales;
    (void)night;
    (void)out;
    return false;
}

bool cardpay_gap(const cardpay_slice_t *cardpay, const sales_slice_t *sales, int32_t night, int64_t *gap_cents) {
    (void)cardpay;
    (void)sales;
    (void)night;
    (void)gap_cents;
    return false;
}
