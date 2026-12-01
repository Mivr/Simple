#include "systems/club/staff/contracts/contracts.h"

const contracts_contract_t *contracts_get(const contracts_slice_t *slice, uint16_t contract) {
    (void)slice;
    (void)contract;
    return NULL;
}

size_t contracts_list(const contracts_slice_t *slice, const contracts_contract_t **out, size_t cap) {
    (void)slice;
    (void)out;
    (void)cap;
    return 0;
}

const contracts_contract_t *contracts_of(const contracts_slice_t *slice, uint32_t person, int32_t day) {
    (void)slice;
    (void)person;
    (void)day;
    return NULL;
}

bool contracts_declared(const contracts_slice_t *slice, uint32_t person, int32_t day) {
    (void)slice;
    (void)person;
    (void)day;
    return false;
}

uint8_t contracts_role(const contracts_slice_t *slice, uint8_t position) {
    (void)slice;
    (void)position;
    return 0;
}

const contracts_approval_t *contracts_approval(const contracts_slice_t *slice, int32_t month_day) {
    (void)slice;
    (void)month_day;
    return NULL;
}

size_t contracts_approved_rows(const contracts_slice_t *slice, int32_t month_day, size_t skip,
                               const contracts_row_t **out, size_t cap) {
    (void)slice;
    (void)month_day;
    (void)skip;
    (void)out;
    (void)cap;
    return 0;
}
