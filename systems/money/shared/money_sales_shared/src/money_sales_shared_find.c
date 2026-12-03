#include "systems/money/shared/money_sales_shared/src/money_sales_shared_part.h"

bool money_sales_shared_night_valid(int32_t night) {
    return night >= MONEY_NIGHT_MIN && night <= MONEY_NIGHT_MAX;
}

uint32_t money_sales_shared_nights_used(const money_sales_shared_sales *state) {
    return state->n_nights < MONEY_SALES_SHARED_NIGHTS_CAP ? state->n_nights : MONEY_SALES_SHARED_NIGHTS_CAP;
}

uint32_t money_sales_shared_night_lower(const money_sales_shared_sales *state, int32_t night) {
    uint32_t low = 0;
    uint32_t high = money_sales_shared_nights_used(state);
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (state->nights[middle].night < night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

uint32_t money_sales_shared_night_index(const money_sales_shared_sales *state, int32_t night) {
    uint32_t position = money_sales_shared_night_lower(state, night);
    if (position < money_sales_shared_nights_used(state) && state->nights[position].night == night) return position;
    return MONEY_SALES_SHARED_NIGHT_ABSENT;
}

uint32_t money_sales_shared_kept_index(const money_sales_shared_sales *state, uint32_t receipt) {
    if (receipt == 0) return MONEY_SALES_SHARED_KEPT_ABSENT;
    for (uint32_t slot = 0; slot < MONEY_SALES_SHARED_KEPT_CAP; slot++) {
        if (state->kept[slot].receipt == receipt) return slot;
    }
    return MONEY_SALES_SHARED_KEPT_ABSENT;
}

bool money_sales_shared_lane_valid(uint8_t lane_register) {
    return lane_register == MONEY_REG_DOOR || lane_register == MONEY_REG_BAR;
}

uint32_t money_sales_shared_lane_of(uint8_t lane_register) {
    return lane_register == MONEY_REG_DOOR ? MONEY_SALES_SHARED_LANE_DOOR : MONEY_SALES_SHARED_LANE_BAR;
}
