#include "systems/club/staff/contracts/contracts.h"

bool contracts_fingerprint(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                           int32_t month_day, contracts_fingerprint_t *out) {
    (void)slice;
    (void)shifts;
    (void)cal;
    (void)month_day;
    (void)out;
    return false;
}

size_t contracts_findings(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                          const people_slice_t *people, int32_t from_day, int32_t to_day, contracts_finding_t *out,
                          size_t cap, size_t *matched) {
    (void)slice;
    (void)shifts;
    (void)cal;
    (void)people;
    (void)from_day;
    (void)to_day;
    (void)out;
    (void)cap;
    (void)matched;
    return 0;
}

bool contracts_coverage(const contracts_slice_t *slice, const shifts_slice_t *shifts, const cal_slice_t *cal,
                        const sales_slice_t *sales, const fiscal_slice_t *fiscal, int32_t night,
                        contracts_coverage_t *out) {
    (void)slice;
    (void)shifts;
    (void)cal;
    (void)sales;
    (void)fiscal;
    (void)night;
    (void)out;
    return false;
}
