#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_part.h"

enum { CLUB_PREFIX_BYTES = 5, DECIMAL_DIGITS = 10 };

static const char outside_money_nothing[] = "";

uint32_t outside_money_up(uint32_t count) {
    return count == UINT32_MAX ? count : count + 1u;
}

uint32_t outside_money_down(uint32_t count) {
    return count == 0 ? 0 : count - 1u;
}

bool outside_money_all_zero(const void *bytes, size_t count) {
    const uint8_t *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

core_str_t outside_money_text(const char *text, size_t bytes) {
    const char *nul = memchr(text, 0, bytes);
    core_str_t view = {text, nul == NULL ? bytes : (size_t)(nul - text)};
    return view;
}

core_str_t outside_money_empty_text(void) {
    core_str_t view = {outside_money_nothing, 0};
    return view;
}

void outside_money_club_inv(uint32_t key, char *inv) {
    char digits[DECIMAL_DIGITS];
    size_t count = 0;
    memset(inv, 0, POS_INV_BYTES);
    memcpy(inv, "CLUB-", CLUB_PREFIX_BYTES);
    do {
        digits[count++] = (char)('0' + key % 10u);
        key /= 10u;
    } while (key != 0);
    for (size_t index = 0; index < count; index++) inv[CLUB_PREFIX_BYTES + index] = digits[count - 1u - index];
}

uint32_t outside_money_item_at(const outside_money_pos *pos, uint32_t key) {
    for (uint32_t slot = 0; slot < POS_ITEMS_CAP; slot++) {
        if (pos->items[slot].key == key) return slot;
    }
    return OUTSIDE_MONEY_MISSING;
}

uint32_t outside_money_change_at(const outside_money_pos *pos, uint32_t change) {
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (pos->changes[slot].change == change) return slot;
    }
    return OUTSIDE_MONEY_MISSING;
}

uint32_t outside_money_change_at_key(const outside_money_pos *pos, uint32_t key) {
    if (key == 0) return OUTSIDE_MONEY_MISSING;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        if (pos->changes[slot].change != 0 && pos->changes[slot].key == key) return slot;
    }
    return OUTSIDE_MONEY_MISSING;
}

uint32_t outside_money_group_at(const outside_money_pos *pos, uint32_t group) {
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (pos->groups[slot].group == group) return slot;
    }
    return OUTSIDE_MONEY_MISSING;
}

uint32_t outside_money_category_at_change(const outside_money_pos *pos, uint32_t change) {
    if (change == 0) return OUTSIDE_MONEY_MISSING;
    for (uint32_t slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (pos->groups[slot].group != 0 && pos->categories[slot].change == change) return slot;
    }
    return OUTSIDE_MONEY_MISSING;
}

void outside_money_free_change_of(outside_money_pos *pos, uint32_t key) {
    uint32_t slot = outside_money_change_at_key(pos, key);
    if (slot == OUTSIDE_MONEY_MISSING) return;
    memset(&pos->changes[slot], 0, sizeof pos->changes[slot]);
    pos->n_changes = outside_money_down(pos->n_changes);
}

void outside_money_category_freed(outside_money_pos *pos, uint32_t slot) {
    memset(&pos->categories[slot], 0, sizeof pos->categories[slot]);
}
