#include <string.h>

#include "systems/outside/shared/outside_money/src/outside_money_glue.h"
#include "systems/outside/shared/outside_money/src/outside_money_part.h"

static void unapplied(outside_money_pos *pos) {
    pos->n_unapplied = outside_money_up(pos->n_unapplied);
}

void outside_money_money_on_pos_group_set(outside_money_money *state, const ev_head *head, const pos_group *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    if (event->group == 0) return;
    uint32_t slot = outside_money_group_at(pos, event->group);
    if (slot == OUTSIDE_MONEY_MISSING) {
        slot = outside_money_group_at(pos, 0);
        if (slot == OUTSIDE_MONEY_MISSING) {
            unapplied(pos);
            return;
        }
        pos->n_groups = outside_money_up(pos->n_groups);
    }
    pos->groups[slot] = *event;
}

void outside_money_money_on_pos_group_dropped(outside_money_money *state, const ev_head *head, const pos_group_id *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    uint32_t slot = event->group == 0 ? OUTSIDE_MONEY_MISSING : outside_money_group_at(pos, event->group);
    if (slot == OUTSIDE_MONEY_MISSING) return;
    memset(&pos->groups[slot], 0, sizeof pos->groups[slot]);
    outside_money_category_freed(pos, slot);
    pos->n_groups = outside_money_down(pos->n_groups);
}

static void write_change(outside_money_change *change, const pos_change_set *event) {
    change->change = event->change;
    change->rev = event->rev;
    change->key = event->key;
    change->price_cents = event->price_cents;
    change->group = event->group;
    change->tax_group = event->tax_group;
    change->unit = event->unit;
    change->kind = event->kind;
    change->state = POS_STATE_WAITING;
    change->mask = event->mask;
    change->forbid = event->forbid;
    memset(change->reason, 0, sizeof change->reason);
}

static void create_local(outside_money_pos *pos, uint32_t slot, uint32_t key) {
    outside_money_item *item = &pos->items[slot];
    memset(item, 0, sizeof *item);
    item->key = key;
    item->flags = POS_FLAG_LOCAL;
    outside_money_club_inv(key, item->inv);
    pos->n_items = outside_money_up(pos->n_items);
}

static void record_change(outside_money_pos *pos, const pos_change_set *event, uint32_t slot, bool fresh) {
    if (fresh) memset(&pos->changes[slot], 0, sizeof pos->changes[slot]);
    if (fresh) pos->n_changes = outside_money_up(pos->n_changes);
    write_change(&pos->changes[slot], event);
}

void outside_money_money_on_pos_change_set(outside_money_money *state, const ev_head *head, const pos_change_set *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    if (event->change == 0 || event->key == 0) return;
    bool needs_item = event->kind == POS_CHANGE_ADD && outside_money_item_at(pos, event->key) == OUTSIDE_MONEY_MISSING;
    uint32_t item_slot = needs_item ? outside_money_item_at(pos, 0) : 0;
    bool fresh = outside_money_change_at(pos, event->change) == OUTSIDE_MONEY_MISSING;
    uint32_t slot = outside_money_change_at(pos, fresh ? 0 : event->change);
    if (slot == OUTSIDE_MONEY_MISSING || item_slot == OUTSIDE_MONEY_MISSING) {
        unapplied(pos);
        return;
    }
    record_change(pos, event, slot, fresh);
    if (needs_item) create_local(pos, item_slot, event->key);
}

static outside_money_change *held_change(outside_money_pos *pos, uint32_t change) {
    uint32_t slot = change == 0 ? OUTSIDE_MONEY_MISSING : outside_money_change_at(pos, change);
    return slot == OUTSIDE_MONEY_MISSING ? NULL : &pos->changes[slot];
}

static outside_money_item *held_item(outside_money_pos *pos, uint32_t key) {
    uint32_t slot = key == 0 ? OUTSIDE_MONEY_MISSING : outside_money_item_at(pos, key);
    return slot == OUTSIDE_MONEY_MISSING ? NULL : &pos->items[slot];
}

void outside_money_money_on_pos_change_named(outside_money_money *state, const ev_head *head, const pos_change_named *event) {
    (void)head;
    outside_money_change *change = held_change(&state->pos, event->change);
    if (change != NULL) memcpy(change->name, event->name, sizeof change->name);
}

void outside_money_money_on_pos_change_applied(outside_money_money *state, const ev_head *head, const pos_change_applied *event) {
    outside_money_pos *pos = &state->pos;
    (void)head;
    outside_money_change *change = held_change(pos, event->change);
    outside_money_item *item = held_item(pos, event->key);
    if (change == NULL || item == NULL || change->key != event->key) return;
    item->pos_id = event->pos_id;
    if (event->outcome == POS_APPLIED_DONE) {
        item->flags = (uint8_t)(item->flags & ~POS_FLAG_LOCAL);
        outside_money_free_change_of(pos, event->key);
        return;
    }
    if (event->outcome != POS_APPLIED_STILL_WAITING) return;
    change->kind = POS_CHANGE_UPDATE;
    change->state = POS_STATE_WAITING;
    memset(change->reason, 0, sizeof change->reason);
}

void outside_money_money_on_pos_change_failed(outside_money_money *state, const ev_head *head, const pos_failure *event) {
    (void)head;
    outside_money_change *change = held_change(&state->pos, event->change);
    if (change == NULL) return;
    change->state = POS_STATE_FAILED;
    memcpy(change->reason, event->reason, sizeof change->reason);
}
