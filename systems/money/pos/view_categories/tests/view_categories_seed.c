#include <string.h>

#include "systems/money/pos/view_categories/tests/view_categories_bench.h"

enum { SEED_TIME_US = 900, FIRST_POS_ID = 1000, NAME_BYTES = 56 };

void vc_copy(char *field, uint32_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = SEED_TIME_US, .stored = true};
    return evtest_kit_step(vc_kit(), &event) == EVTEST_OK;
}

bool vc_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = SEED_TIME_US, .stored = true};
    return evtest_kit_fold(vc_kit(), &event) == EVTEST_OK;
}

bool vc_group(uint32_t group, const char *name) {
    pos_group put = {.group = group};
    vc_copy(put.name, sizeof put.name, name);
    if (strlen(name) > sizeof put.name) put.flags = POS_FLAG_NAME_CUT;
    return step(POS_PUT_GROUP, &put, sizeof put);
}

pos_put_item vc_put_of(uint32_t pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item put = {.pos_id = pos_id, .prev_pos_id = pos_id, .price_cents = price_cents, .tax_group = VC_TAX, .unit = VC_UNIT};
    put.groups[0] = group;
    put.n_groups = group == 0u ? 0u : 1u;
    put.inv[0] = 'P';
    put.inv[1] = (char)('0' + pos_id / 1000u % 10u);
    put.inv[2] = (char)('0' + pos_id / 100u % 10u);
    put.inv[3] = (char)('0' + pos_id / 10u % 10u);
    put.inv[4] = (char)('0' + pos_id % 10u);
    return put;
}

bool vc_put(const pos_put_item *put, const char *name) {
    pos_put_name named = {.pos_id = put->pos_id};
    vc_copy(named.name, sizeof named.name, name);
    if (strlen(name) > sizeof named.name) named.flags = POS_FLAG_NAME_CUT;
    return step(POS_PUT_ITEM, put, sizeof *put) && step(POS_PUT_ITEM_NAME, &named, sizeof named);
}

bool vc_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name) {
    pos_put_item put = vc_put_of(pos_id, price_cents, group);
    return vc_put(&put, name);
}

bool vc_pull_complete(uint32_t last_pos_id, uint32_t count) {
    pos_pull_complete done = {last_pos_id, count};
    return step(POS_PULL_COMPLETE, &done, sizeof done);
}

static bool menu_groups(void) {
    return vc_group(VC_COCKTAILS, "Cocktails") && vc_group(VC_HOT, "Hot drinks") && vc_group(VC_SOFT, "Soft drinks") &&
           vc_group(VC_DOOR, "Вход") && vc_group(VC_SPECIALS, "Specials");
}

static bool menu_items(void) {
    pos_put_item retired = vc_put_of(31, 250, VC_SOFT);
    retired.forbid = 1;
    return vc_item(17, 650, VC_COCKTAILS, "Gin tonic") && vc_item(18, 700, VC_COCKTAILS, "Mojito") &&
           vc_item(22, 200, VC_HOT, "Espresso") && vc_item(23, 280, VC_HOT, "Cappuccino") &&
           vc_item(30, 400, VC_SOFT, "Лимонада") && vc_put(&retired, "Айрян") && vc_item(40, 1000, VC_DOOR, "Вход вечер");
}

bool vc_menu(void) {
    return vc_reset() && menu_groups() && menu_items();
}

bool vc_listed_menu(void) {
    return vc_menu() && vc_category_listed(VC_COCKTAILS, 3) && vc_category_listed(VC_HOT, 4) && vc_category_listed(VC_SOFT, 5) &&
           vc_category_listed(VC_SPECIALS, 9) && vc_category_stand(VC_DOOR, 3, "Door printer");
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

bool vc_many_products(uint32_t count) {
    char name[NAME_BYTES + 1];
    bool seeded = vc_reset() && vc_group(VC_COCKTAILS, "Cocktails");
    for (uint32_t number = 0; number < count && seeded; number++) {
        seeded = vc_item(FIRST_POS_ID + number, 650, VC_COCKTAILS, many_name(number, name));
    }
    return seeded;
}

bool vc_change(const vc_change_spec *spec) {
    pos_change_set set = {.change = spec->change, .rev = spec->rev, .key = spec->key, .price_cents = spec->price_cents,
                          .group = spec->group, .tax_group = VC_TAX, .unit = VC_UNIT, .kind = spec->kind,
                          .mask = spec->mask, .forbid = spec->forbid};
    pos_change_named named = {.change = spec->change};
    if (!vc_fold(POS_CHANGE_SET, &set, sizeof set)) return false;
    if (spec->name == NULL) return true;
    vc_copy(named.name, sizeof named.name, spec->name);
    return vc_fold(POS_CHANGE_NAMED, &named, sizeof named);
}

bool vc_add_tonic(uint8_t forbid) {
    vc_change_spec spec = {.change = 1, .rev = 1, .key = 8, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .forbid = forbid,
                           .price_cents = 320, .group = VC_SOFT, .name = "Тоник"};
    return vc_change(&spec);
}

bool vc_update(uint32_t change, uint32_t pos_id, uint8_t mask, int32_t price_cents) {
    vc_change_spec spec = {.change = change, .rev = 1, .key = vc_key_of(pos_id), .kind = POS_CHANGE_UPDATE, .mask = mask,
                           .price_cents = price_cents};
    return vc_change(&spec);
}

bool vc_retire(uint32_t change, uint32_t pos_id, uint8_t forbid) {
    vc_change_spec spec = {.change = change, .rev = 1, .key = vc_key_of(pos_id), .kind = POS_CHANGE_UPDATE,
                           .mask = POS_FIELD_SALES, .forbid = forbid};
    return vc_change(&spec);
}

bool vc_failed(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure failed = {.change = change, .rev = rev};
    vc_copy(failed.reason, sizeof failed.reason, reason);
    return vc_fold(POS_CHANGE_FAILED, &failed, sizeof failed);
}

bool vc_applied(uint32_t change, uint32_t key, uint32_t pos_id) {
    pos_change_applied applied = {.change = change, .rev = 1, .key = key, .pos_id = pos_id, .outcome = POS_APPLIED_DONE};
    return vc_fold(POS_CHANGE_APPLIED, &applied, sizeof applied);
}

bool vc_local_category(uint32_t change, uint32_t local_key, const char *name) {
    pos_category_change_set set = {.change = change, .rev = 1, .group = POS_GROUP_LOCAL + local_key, .kind = POS_CHANGE_ADD,
                                   .mask = POS_CATEGORY_FIELD_NAME};
    vc_copy(set.name, sizeof set.name, name);
    return vc_fold(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

bool vc_category_update(const vc_category_spec *spec) {
    pos_category_change_set set = {.change = spec->change, .rev = spec->rev, .group = spec->group, .order = spec->order,
                                   .kind = spec->kind, .mask = spec->mask};
    if (spec->name != NULL) vc_copy(set.name, sizeof set.name, spec->name);
    return vc_fold(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

bool vc_category_failed(uint32_t change, const char *reason) {
    pos_failure failed = {.change = change, .rev = 1};
    vc_copy(failed.reason, sizeof failed.reason, reason);
    return vc_fold(POS_CATEGORY_FAILED, &failed, sizeof failed);
}

bool vc_category_listed(uint32_t group, int32_t order) {
    pos_category_set set = {.group = group, .order = order};
    return vc_fold(POS_CATEGORY_SET, &set, sizeof set);
}

bool vc_category_stand(uint32_t group, uint32_t stand, const char *stand_name) {
    pos_category_set set = {.group = group, .order = 7, .stand = stand};
    vc_copy(set.stand_name, sizeof set.stand_name, stand_name);
    return vc_fold(POS_CATEGORY_SET, &set, sizeof set);
}

bool vc_category_applied(uint32_t change, uint32_t local_key, uint32_t pos_group) {
    pos_category_applied applied = {.change = change, .rev = 1, .group = POS_GROUP_LOCAL + local_key, .pos_group = pos_group,
                                    .outcome = POS_APPLIED_DONE};
    return vc_fold(POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

uint32_t vc_key_of(uint32_t pos_id) {
    return items_key_of_pos_id(vc_image(), pos_id);
}
