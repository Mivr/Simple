#include "systems/club/books/fiscal/fiscal.h"

bool fiscal_expected(const sales_slice_t *sales, uint8_t register_kind, int32_t month_day, fiscal_expected_t *out) {
    (void)sales;
    (void)register_kind;
    (void)month_day;
    (void)out;
    return false;
}

bool fiscal_device_check(const fiscal_slice_t *fiscal, uint8_t device, int32_t month_day, fiscal_device_check_t *out) {
    (void)fiscal;
    (void)device;
    (void)month_day;
    (void)out;
    return false;
}

bool fiscal_compare(const fiscal_slice_t *fiscal, const sales_slice_t *sales, uint8_t register_kind, int32_t month_day,
                    fiscal_compare_t *out) {
    (void)fiscal;
    (void)sales;
    (void)register_kind;
    (void)month_day;
    (void)out;
    return false;
}

bool fiscal_register_month(const fiscal_slice_t *fiscal, const sales_slice_t *sales, uint8_t register_kind,
                           int32_t month_day, fiscal_register_month_t *out) {
    (void)fiscal;
    (void)sales;
    (void)register_kind;
    (void)month_day;
    (void)out;
    return false;
}
