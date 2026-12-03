#include <string.h>

#include "systems/money/pos/items/src/items_part.h"

static void info_of(const items_menu *menu, const items_change *change, items_change_info *out) {
    uint32_t slot = items_item_at(menu, change->key);
    memset(out, 0, sizeof *out);
    out->change = change->change;
    out->rev = change->rev;
    out->key = change->key;
    out->price_cents = change->price_cents;
    out->group = change->group;
    out->tax_group = change->tax_group;
    out->unit = change->unit;
    out->kind = change->kind;
    out->state = change->state;
    out->mask = change->mask;
    out->forbid = change->forbid;
    out->name = (change->mask & POS_FIELD_NAME) != 0 ? items_text(change->name, POS_NAME_BYTES) : items_empty_text();
    out->reason = items_text(change->reason, POS_REASON_BYTES);
    out->inv = slot == ITEMS_MISSING ? items_empty_text() : items_text(menu->items[slot].inv, POS_INV_BYTES);
    out->pos_id = slot == ITEMS_MISSING ? 0 : menu->items[slot].pos_id;
}

bool items_change_of(const items_menu *menu, uint32_t key, items_change_info *out) {
    if (menu == NULL || key == 0 || out == NULL) return false;
    uint32_t slot = items_change_at_key(menu, key);
    if (slot == ITEMS_MISSING) return false;
    info_of(menu, &menu->changes[slot], out);
    return true;
}

bool items_change_get(const items_menu *menu, uint32_t change, items_change_info *out) {
    if (menu == NULL || change == 0 || out == NULL) return false;
    uint32_t slot = items_change_at(menu, change);
    if (slot == ITEMS_MISSING) return false;
    info_of(menu, &menu->changes[slot], out);
    return true;
}

static uint32_t next_above(const items_menu *menu, uint32_t after) {
    uint32_t best = 0;
    for (uint32_t slot = 0; slot < POS_CHANGES_CAP; slot++) {
        uint32_t change = menu->changes[slot].change;
        if (change > after && (best == 0 || change < best)) best = change;
    }
    return best;
}

size_t items_changes(const items_menu *menu, uint32_t *changes, size_t cap) {
    size_t count = 0;
    uint32_t after = 0;
    if (menu == NULL || changes == NULL) return 0;
    while (count < cap) {
        after = next_above(menu, after);
        if (after == 0) break;
        changes[count++] = after;
    }
    return count;
}

void items_change_counts(const items_menu *menu, uint32_t *waiting, uint32_t *failed) {
    uint32_t waiting_count = 0, failed_count = 0;
    for (uint32_t slot = 0; menu != NULL && slot < POS_CHANGES_CAP; slot++) {
        if (menu->changes[slot].change == 0) continue;
        waiting_count += menu->changes[slot].state == POS_STATE_WAITING ? 1u : 0u;
        failed_count += menu->changes[slot].state == POS_STATE_FAILED ? 1u : 0u;
    }
    if (waiting != NULL) *waiting = waiting_count;
    if (failed != NULL) *failed = failed_count;
}
