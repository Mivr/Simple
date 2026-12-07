#include <string.h>

#include "tools/convert/money/old/old_pos.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    CATEGORY_LISTED = 1,
    CHANGE_UPDATE = 2,
    FIELDS_NAME_PRICE = 3,
    REJECT_BAD_PRICE = 6,
    TAX_GROUP = 2,
    STAND = 2,
    DRINKS = 3
};

static void copy_text(char *into, size_t capacity, const char *from) {
    size_t length = strlen(from);
    memcpy(into, from, length < capacity ? length : capacity);
}

static void group(uint32_t number, const char *name) {
    old_pos_group_t payload;
    memset(&payload, 0, sizeof payload);
    payload.group = number;
    copy_text(payload.name, sizeof payload.name, name);
    fixture_fact(OLD_POS_GROUP_SET, &payload, sizeof payload);
}

static void category(uint32_t number, int32_t order, const char *stand) {
    old_pos_category_set_t payload;
    memset(&payload, 0, sizeof payload);
    payload.group = number;
    payload.order = order;
    payload.stand = STAND;
    payload.flags = CATEGORY_LISTED;
    copy_text(payload.stand_name, sizeof payload.stand_name, stand);
    fixture_fact(OLD_POS_CATEGORY_SET, &payload, sizeof payload);
}

static void item(uint32_t key, uint32_t pos_id, int32_t price, const char *name) {
    old_pos_item_set_t set;
    old_pos_item_named_t named;
    memset(&set, 0, sizeof set);
    set.key = key;
    set.pos_id = pos_id;
    set.price_cents = price;
    set.tax_group = TAX_GROUP;
    set.unit = 1;
    set.groups[0] = DRINKS;
    set.n_groups = 1;
    copy_text(set.inv, sizeof set.inv, "ITEM-0001");
    fixture_fact(OLD_POS_ITEM_SET, &set, sizeof set);
    memset(&named, 0, sizeof named);
    named.key = key;
    copy_text(named.name, sizeof named.name, name);
    fixture_fact(OLD_POS_ITEM_NAMED, &named, sizeof named);
}

static void change(uint32_t number, uint32_t key, int32_t price, const char *name) {
    old_pos_change_set_t set;
    old_pos_change_named_t named;
    memset(&set, 0, sizeof set);
    set.change = number;
    set.rev = 1;
    set.key = key;
    set.price_cents = price;
    set.kind = CHANGE_UPDATE;
    set.mask = FIELDS_NAME_PRICE;
    fixture_fact(OLD_POS_CHANGE_SET, &set, sizeof set);
    memset(&named, 0, sizeof named);
    named.change = number;
    copy_text(named.name, sizeof named.name, name);
    fixture_fact(OLD_POS_CHANGE_NAMED, &named, sizeof named);
}

void fixture_pos(void) {
    old_pos_rejected_t rejected;
    group(DRINKS, "Drinks");
    category(DRINKS, 10, "Main bar");
    item(1, 501, 450, "Lemonade");
    item(2, 502, 380, "Caf\xc3\xa9 cr\xc3\xa8me");
    change(1, 1, 500, "Lemonade big");
    memset(&rejected, 0, sizeof rejected);
    rejected.command = OLD_POS_PUT_ITEM;
    rejected.reason = REJECT_BAD_PRICE;
    rejected.key = 7;
    fixture_fact(OLD_POS_REJECTED, &rejected, sizeof rejected);
}
