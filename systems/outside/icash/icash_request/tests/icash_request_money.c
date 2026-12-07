#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return icash_request_bench_fold(kind, bytes, length) == EVTEST_OK;
}

static void copy_text(char *place, size_t cap, const char *text) {
    size_t length = text == NULL ? 0 : strlen(text);
    memset(place, 0, cap);
    if (length > 0) memcpy(place, text, length < cap ? length : cap);
}

static bool group_with(uint32_t group, const char *name, uint8_t name_flags, const pos_category_set *listed) {
    pos_group named;
    memset(&named, 0, sizeof named);
    named.group = group;
    named.flags = name_flags;
    copy_text(named.name, sizeof named.name, name);
    return folded(OUTSIDE_FOREIGN_POS_GROUP_SET, &named, sizeof named) &&
           folded(OUTSIDE_FOREIGN_POS_CATEGORY_SET, listed, sizeof *listed);
}

bool fx_group(uint32_t group, const char *name, int32_t order, uint8_t flags) {
    pos_category_set listed;
    memset(&listed, 0, sizeof listed);
    listed.group = group;
    listed.order = order;
    listed.flags = flags;
    return group_with(group, name, 0, &listed);
}

bool fx_group_cut(uint32_t group, const char *name, int32_t order) {
    pos_category_set listed;
    memset(&listed, 0, sizeof listed);
    listed.group = group;
    listed.order = order;
    return group_with(group, name, POS_FLAG_NAME_CUT, &listed);
}

bool fx_item(uint32_t key, uint32_t pos_id) {
    pos_item_set item;
    memset(&item, 0, sizeof item);
    item.key = key;
    item.pos_id = pos_id;
    item.tax_group = FX_TAX_GROUP;
    item.unit = FX_UNIT;
    copy_text(item.inv, sizeof item.inv, "INV-41");
    return folded(OUTSIDE_FOREIGN_POS_ITEM_SET, &item, sizeof item);
}

static bool named(uint32_t change, const char *name) {
    pos_change_named event;
    memset(&event, 0, sizeof event);
    event.change = change;
    copy_text(event.name, sizeof event.name, name);
    return name == NULL || folded(OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &event, sizeof event);
}

uint32_t fx_add_in(uint32_t change, uint32_t key, int32_t price_cents, uint32_t group) {
    pos_change_set set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.key = key;
    set.price_cents = price_cents;
    set.group = group;
    set.tax_group = FX_TAX_GROUP;
    set.unit = FX_UNIT;
    set.kind = POS_CHANGE_ADD;
    set.mask = POS_FIELDS_ALL;
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_SET, &set, sizeof set) ? change : 0u;
}

uint32_t fx_add(uint32_t change, uint32_t key, const char *name, int32_t price_cents) {
    if (fx_add_in(change, key, price_cents, FX_DRINKS) == 0 || !named(change, name)) return 0;
    return change;
}

uint32_t fx_update(uint32_t change, uint32_t key, const pos_change_set *base, const char *name) {
    pos_change_set set = *base;
    set.change = change;
    set.key = key;
    set.kind = POS_CHANGE_UPDATE;
    if (set.rev == 0) set.rev = 1;
    if (!folded(OUTSIDE_FOREIGN_POS_CHANGE_SET, &set, sizeof set) || !named(change, name)) return 0;
    return change;
}

bool fx_change_done(uint32_t change, uint32_t key, uint32_t pos_id) {
    pos_change_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.key = key;
    applied.pos_id = pos_id;
    applied.outcome = POS_APPLIED_DONE;
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_APPLIED, &applied, sizeof applied);
}

bool fx_change_failed(uint32_t change, uint32_t rev) {
    pos_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    copy_text(failure.reason, sizeof failure.reason, "refused by the till");
    return folded(OUTSIDE_FOREIGN_POS_CHANGE_FAILED, &failure, sizeof failure);
}

pos_category_change_set fx_category_of(uint32_t change, uint32_t group, uint16_t order, uint8_t mask) {
    pos_category_change_set set;
    memset(&set, 0, sizeof set);
    set.change = change;
    set.rev = 1;
    set.group = group;
    set.order = order;
    set.mask = mask;
    return set;
}

bool fx_category(const pos_category_change_set *base, uint8_t kind, const char *name) {
    pos_category_change_set set = *base;
    set.kind = kind;
    copy_text(set.name, sizeof set.name, name);
    return folded(OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

bool fx_category_failed(uint32_t change, uint32_t rev) {
    pos_failure failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    copy_text(failure.reason, sizeof failure.reason, "refused by the till");
    return folded(OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &failure, sizeof failure);
}

bool fx_category_done(uint32_t change, uint32_t group, uint32_t pos_group) {
    pos_category_applied applied;
    memset(&applied, 0, sizeof applied);
    applied.change = change;
    applied.rev = 1;
    applied.group = group;
    applied.pos_group = pos_group;
    applied.outcome = POS_APPLIED_DONE;
    return folded(OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

icash_arg fx_push_arg(uint32_t change, uint32_t rev, uint32_t group) {
    icash_arg arg = icash_request_bench_arg();
    arg.item_id = change;
    arg.rev = rev;
    arg.group = group;
    return arg;
}
