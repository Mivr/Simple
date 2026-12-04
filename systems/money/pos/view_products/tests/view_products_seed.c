#include <string.h>

#include "systems/money/pos/view_products/tests/view_products_bench.h"

enum { SEED_TIME_US = 900, FIRST_POS_ID = 1000, NAME_BYTES = 56 };

void vp_copy(char *field, uint32_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = SEED_TIME_US, .stored = true};
    return evtest_kit_step(vp_kit(), &event) == EVTEST_OK;
}

bool vp_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = SEED_TIME_US, .stored = true};
    return evtest_kit_fold(vp_kit(), &event) == EVTEST_OK;
}

bool vp_group(uint32_t group, const char *name) {
    pos_group put = {.group = group};
    vp_copy(put.name, sizeof put.name, name);
    if (strlen(name) > sizeof put.name) put.flags = POS_FLAG_NAME_CUT;
    return step(POS_PUT_GROUP, &put, sizeof put);
}

pos_put_item vp_put_of(uint32_t pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item put = {.pos_id = pos_id, .prev_pos_id = pos_id, .price_cents = price_cents, .tax_group = VP_TAX, .unit = VP_UNIT};
    put.groups[0] = group;
    put.n_groups = group == 0u ? 0u : 1u;
    put.inv[0] = 'P';
    put.inv[1] = (char)('0' + pos_id / 1000u % 10u);
    put.inv[2] = (char)('0' + pos_id / 100u % 10u);
    put.inv[3] = (char)('0' + pos_id / 10u % 10u);
    put.inv[4] = (char)('0' + pos_id % 10u);
    return put;
}

bool vp_put(const pos_put_item *put, const char *name) {
    pos_put_name named = {.pos_id = put->pos_id};
    vp_copy(named.name, sizeof named.name, name);
    if (strlen(name) > sizeof named.name) named.flags = POS_FLAG_NAME_CUT;
    return step(POS_PUT_ITEM, put, sizeof *put) && step(POS_PUT_ITEM_NAME, &named, sizeof named);
}

bool vp_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name) {
    pos_put_item put = vp_put_of(pos_id, price_cents, group);
    return vp_put(&put, name);
}

bool vp_pull_complete(uint32_t last_pos_id, uint32_t count) {
    pos_pull_complete done = {last_pos_id, count};
    return step(POS_PULL_COMPLETE, &done, sizeof done);
}

static bool menu_groups(void) {
    return vp_group(VP_COCKTAILS, "Cocktails") && vp_group(VP_HOT, "Hot drinks") && vp_group(VP_SOFT, "Soft drinks") &&
           vp_group(VP_DOOR, "Вход") && vp_group(VP_SPECIALS, "Specials");
}

static bool menu_items(void) {
    pos_put_item retired = vp_put_of(31, 250, VP_SOFT);
    retired.forbid = 1;
    return vp_item(17, 650, VP_COCKTAILS, "Gin tonic") && vp_item(18, 700, VP_COCKTAILS, "Mojito") &&
           vp_item(22, 200, VP_HOT, "Espresso") && vp_item(23, 280, VP_HOT, "Cappuccino") &&
           vp_item(30, 400, VP_SOFT, "Лимонада") && vp_put(&retired, "Айрян") && vp_item(40, 1000, VP_DOOR, "Вход вечер");
}

bool vp_menu(void) {
    return vp_reset() && menu_groups() && menu_items();
}

static const char *many_name(uint32_t number, char *storage) {
    static const char prefix[] = "Коктейл с дълго име номер ";
    memset(storage, 0, NAME_BYTES + 1u);
    memcpy(storage, prefix, sizeof prefix - 1u);
    storage[sizeof prefix - 1u] = (char)('0' + number / 100u % 10u);
    storage[sizeof prefix] = (char)('0' + number / 10u % 10u);
    storage[sizeof prefix + 1u] = (char)('0' + number % 10u);
    return storage;
}

bool vp_many_products(uint32_t count) {
    char name[NAME_BYTES + 1];
    bool seeded = vp_reset() && vp_group(VP_COCKTAILS, "Cocktails");
    for (uint32_t number = 0; number < count && seeded; number++) {
        seeded = vp_item(FIRST_POS_ID + number, 650, VP_COCKTAILS, many_name(number, name));
    }
    return seeded;
}

bool vp_change(const vp_change_spec *spec) {
    pos_change_set set = {.change = spec->change, .rev = spec->rev, .key = spec->key, .price_cents = spec->price_cents,
                          .group = spec->group, .tax_group = VP_TAX, .unit = VP_UNIT, .kind = spec->kind,
                          .mask = spec->mask, .forbid = spec->forbid};
    pos_change_named named = {.change = spec->change};
    if (!vp_fold(POS_CHANGE_SET, &set, sizeof set)) return false;
    if (spec->name == NULL) return true;
    vp_copy(named.name, sizeof named.name, spec->name);
    return vp_fold(POS_CHANGE_NAMED, &named, sizeof named);
}

bool vp_add_tonic(uint8_t forbid) {
    vp_change_spec spec = {.change = 1, .rev = 1, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .forbid = forbid,
                           .price_cents = 320, .group = VP_SOFT, .name = "Тоник"};
    return vp_change(&spec);
}

bool vp_update(uint32_t change, uint32_t pos_id, uint8_t mask, int32_t price_cents) {
    vp_change_spec spec = {.change = change, .rev = 1, .key = vp_key_of(pos_id), .kind = POS_CHANGE_UPDATE, .mask = mask,
                           .price_cents = price_cents};
    return vp_change(&spec);
}

bool vp_retire(uint32_t change, uint32_t pos_id, uint8_t forbid) {
    vp_change_spec spec = {.change = change, .rev = 1, .key = vp_key_of(pos_id), .kind = POS_CHANGE_UPDATE,
                           .mask = POS_FIELD_SALES, .forbid = forbid};
    return vp_change(&spec);
}

bool vp_failed(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure failed = {.change = change, .rev = rev};
    vp_copy(failed.reason, sizeof failed.reason, reason);
    return vp_fold(POS_CHANGE_FAILED, &failed, sizeof failed);
}

bool vp_applied(uint32_t change, uint32_t key, uint32_t pos_id) {
    pos_change_applied applied = {.change = change, .rev = 1, .key = key, .pos_id = pos_id, .outcome = POS_APPLIED_DONE};
    return vp_fold(POS_CHANGE_APPLIED, &applied, sizeof applied);
}

bool vp_local_category(uint32_t change, uint32_t local_key, const char *name) {
    pos_category_change_set set = {.change = change, .rev = 1, .group = POS_GROUP_LOCAL + local_key, .kind = POS_CHANGE_ADD,
                                   .mask = POS_CATEGORY_FIELD_NAME};
    vp_copy(set.name, sizeof set.name, name);
    return vp_fold(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

bool vp_category_failed(uint32_t change, const char *reason) {
    pos_failure failed = {.change = change, .rev = 1};
    vp_copy(failed.reason, sizeof failed.reason, reason);
    return vp_fold(POS_CATEGORY_FAILED, &failed, sizeof failed);
}

bool vp_category_listed(uint32_t group) {
    pos_category_set set = {.group = group, .order = 3};
    return vp_fold(POS_CATEGORY_SET, &set, sizeof set);
}

uint32_t vp_key_of(uint32_t pos_id) {
    return items_key_of_pos_id(vp_image(), pos_id);
}
