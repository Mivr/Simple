#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"

#include <string.h>

enum { SEED_TIME_US = 900 };

void ask_bench_copy(char *field, uint32_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

static bool step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = SEED_TIME_US, .stored = true};
    return evtest_kit_step(pos_ask_bench_kit(), &event) == EVTEST_OK;
}

bool pos_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = SEED_TIME_US, .stored = true};
    return evtest_kit_fold(pos_ask_bench_kit(), &event) == EVTEST_OK;
}

bool ask_bench_group(uint32_t group, const char *name) {
    pos_group put = {.group = group};
    ask_bench_copy(put.name, sizeof put.name, name);
    return step(POS_PUT_GROUP, &put, sizeof put);
}

static bool put_named(const pos_put_item *put, const char *name) {
    pos_put_name named = {.pos_id = put->pos_id};
    ask_bench_copy(named.name, sizeof named.name, name);
    return step(POS_PUT_ITEM, put, sizeof *put) && step(POS_PUT_ITEM_NAME, &named, sizeof named);
}

static pos_put_item put_of(uint32_t pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item put = {.pos_id = pos_id, .prev_pos_id = pos_id, .price_cents = price_cents,
                        .tax_group = ASK_BENCH_TAX, .unit = ASK_BENCH_UNIT};
    put.groups[0] = group;
    put.n_groups = group == 0u ? 0u : 1u;
    put.inv[0] = 'P';
    put.inv[1] = (char)('0' + pos_id / 1000u % 10u);
    put.inv[2] = (char)('0' + pos_id / 100u % 10u);
    put.inv[3] = (char)('0' + pos_id / 10u % 10u);
    put.inv[4] = (char)('0' + pos_id % 10u);
    return put;
}

bool ask_bench_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name) {
    pos_put_item put = put_of(pos_id, price_cents, group);
    return put_named(&put, name);
}

bool ask_bench_retired(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name) {
    pos_put_item put = put_of(pos_id, price_cents, group);
    put.forbid = 1;
    return put_named(&put, name);
}

typedef struct seed_item {
    uint32_t pos_id;
    int32_t price_cents;
    uint32_t group;
    const char *name;
} seed_item;

static const seed_item old_items[] = {
    {17, 650, ASK_BENCH_COCKTAILS, "Gin tonic"}, {18, 700, ASK_BENCH_COCKTAILS, "Mojito"},
    {22, 200, ASK_BENCH_HOT, "Espresso"},        {23, 280, ASK_BENCH_HOT, "Cappuccino"},
    {30, 400, ASK_BENCH_SOFT, "Лимонада"},
};

bool ask_bench_menu_of_old_fixture(void) {
    static const uint32_t groups[] = {ASK_BENCH_COCKTAILS, ASK_BENCH_HOT, ASK_BENCH_SOFT, ASK_BENCH_DOOR,
                                      ASK_BENCH_SPECIALS};
    static const char *const group_names[] = {"Cocktails", "Hot drinks", "Soft drinks", "Вход", "Specials"};
    bool seeded = true;
    for (size_t index = 0; index < sizeof groups / sizeof groups[0]; index++) {
        seeded = seeded && ask_bench_group(groups[index], group_names[index]);
    }
    for (size_t index = 0; index < sizeof old_items / sizeof old_items[0]; index++) {
        const seed_item *item = &old_items[index];
        seeded = seeded && ask_bench_item(item->pos_id, item->price_cents, item->group, item->name);
    }
    seeded = seeded && ask_bench_retired(31, 250, ASK_BENCH_SOFT, "Айрян");
    return seeded && ask_bench_item(40, 1000, ASK_BENCH_DOOR, "Вход вечер");
}

bool ask_bench_category_add(uint32_t change, uint32_t key, const char *name) {
    pos_category_change_set set = {.change = change, .rev = 1, .group = POS_GROUP_LOCAL + key,
                                   .kind = POS_CHANGE_ADD, .mask = POS_CATEGORY_FIELD_NAME};
    ask_bench_copy(set.name, sizeof set.name, name);
    return pos_ask_bench_fold(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

bool ask_bench_category_failed(uint32_t change, const char *reason) {
    pos_failure failed = {.change = change, .rev = 1};
    ask_bench_copy(failed.reason, sizeof failed.reason, reason);
    return pos_ask_bench_fold(POS_CATEGORY_FAILED, &failed, sizeof failed);
}

bool ask_bench_category_listed(uint32_t group) {
    pos_category_set set = {.group = group, .order = 3};
    return pos_ask_bench_fold(POS_CATEGORY_SET, &set, sizeof set);
}

bool ask_bench_category_gone(uint32_t group) {
    pos_group_id gone = {.group = group};
    return pos_ask_bench_fold(POS_CATEGORY_GONE, &gone, sizeof gone);
}
