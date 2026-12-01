#include "systems/club/staff/contracts/contracts.h"

bool contracts_public_holiday(int32_t day) {
    (void)day;
    return false;
}

bool contracts_shift_minutes(int64_t start_utc, int64_t end_utc, uint8_t break_minutes, contracts_minutes_t *out) {
    (void)start_utc;
    (void)end_utc;
    (void)break_minutes;
    (void)out;
    return false;
}

int32_t contracts_norm_minutes(const contracts_contract_t *contract, int32_t from_day, int32_t to_day) {
    (void)contract;
    (void)from_day;
    (void)to_day;
    return 0;
}

bool contracts_period(const contracts_contract_t *contract, int32_t day, int32_t *from_day, int32_t *to_day) {
    (void)contract;
    (void)day;
    (void)from_day;
    (void)to_day;
    return false;
}
