#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_part.h"

uint32_t outside_money_used(uint32_t count, uint32_t cap) {
    return count < cap ? count : cap;
}

uint32_t outside_money_night_lower(const int32_t *nights, uint32_t used, int32_t night) {
    uint32_t low = 0;
    uint32_t high = used;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2u;
        if (nights[middle] < night) {
            low = middle + 1u;
        } else {
            high = middle;
        }
    }
    return low;
}

bool outside_money_night_held(const int32_t *nights, uint32_t used, int32_t night) {
    uint32_t position = outside_money_night_lower(nights, used, night);
    return position < used && nights[position] == night;
}

void outside_money_night_insert(int32_t *nights, uint32_t *count, uint32_t cap, int32_t night) {
    uint32_t used = outside_money_used(*count, cap);
    uint32_t position = outside_money_night_lower(nights, used, night);
    if (position < used && nights[position] == night) return;
    if (used >= cap) return;
    memmove(&nights[position + 1u], &nights[position], (size_t)(used - position) * sizeof nights[0]);
    nights[position] = night;
    *count = used + 1u;
}
