#include <stdio.h>
#include <string.h>

#include "systems/money/pos/items/tests/items_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 8388608, MICROSECONDS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static items_state instance_state;
static items_state image;
static evtest_kit kit;
static bool refusing;

static void refuser_on_applied(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, POS_PUT_ITEM, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = POS_CHANGE_APPLIED, .least = sizeof(pos_change_applied), .entry = &pos_change_applied_entry,
     .handle = refuser_on_applied},
};

static const ev_module refuser_module = {.name = "pos.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance instances[] = {
    {.module = &items_module, .state = &instance_state, .state_bytes = sizeof instance_state},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {.name = "pos", .catalog = &pos_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {POS_PUT_ITEM, &pos_put_item_entry},
    {POS_PUT_ITEM_NAME, &pos_put_item_name_entry},
    {POS_PUT_GROUP, &pos_put_group_entry},
    {POS_PULL_COMPLETE, &pos_pull_complete_entry},
};

bool items_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "pos.items", .area = area,
                            .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = false;
    memset(&image, 0, sizeof image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *items_bench_kit(void) {
    return &kit;
}

const items_menu *items_bench_menu(void) {
    return &instance_state.menu;
}

items_menu *items_bench_image(void) {
    return &image.menu;
}

bool items_bench_preset_image(void) {
    return evtest_kit_preset(&kit, "pos.menu", &image.menu, sizeof image.menu) == EVTEST_OK;
}

void items_bench_refusing(bool value) {
    refusing = value;
}

static evtest_rc step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload,
                          .time_us = (int64_t)BENCH_NOW * MICROSECONDS, .stored = true};
    return evtest_kit_step(&kit, &event);
}

bool items_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload,
                          .time_us = (int64_t)BENCH_NOW * MICROSECONDS, .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

evtest_rc bench_put_item(const pos_put_item *put) {
    return step(POS_PUT_ITEM, put, sizeof *put);
}

evtest_rc bench_put_name_raw(const pos_put_name *put) {
    return step(POS_PUT_ITEM_NAME, put, sizeof *put);
}

evtest_rc items_bench_put_name(uint32_t pos_id, const char *name) {
    pos_put_name put = {.pos_id = pos_id};
    bench_copy(put.name, sizeof put.name, name);
    return bench_put_name_raw(&put);
}

evtest_rc bench_put_group_raw(const pos_group *put) {
    return step(POS_PUT_GROUP, put, sizeof *put);
}

evtest_rc bench_put_group(uint32_t group, const char *name) {
    pos_group put = {.group = group};
    bench_copy(put.name, sizeof put.name, name);
    return bench_put_group_raw(&put);
}

evtest_rc bench_pull_complete(uint32_t last_pos_id, uint32_t count) {
    pos_pull_complete done = {.last_pos_id = last_pos_id, .count = count};
    return step(POS_PULL_COMPLETE, &done, sizeof done);
}

void bench_copy(char *field, size_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

pos_put_item bench_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item put = {.pos_id = pos_id, .prev_pos_id = prev_pos_id, .price_cents = price_cents,
                        .tax_group = BENCH_TAX, .unit = BENCH_UNIT};
    char inv[32];
    put.groups[0] = group;
    put.n_groups = group == 0 ? 0 : 1;
    (void)snprintf(inv, sizeof inv, "BAR-%u", (unsigned)pos_id);
    bench_copy(put.inv, sizeof put.inv, inv);
    return put;
}

void items_bench_pull(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item put = bench_item(pos_id, prev_pos_id, price_cents, group);
    (void)bench_put_item(&put);
}

bool items_bench_open_menu(void) {
    static const char *names[] = {"Gin tonic", "Espresso", "Лимонада", "Мохито"};
    static const uint32_t ids[] = {BENCH_GIN, BENCH_ESPRESSO, BENCH_LEMONADE, BENCH_MOJITO};
    static const int32_t prices[] = {650, 200, 400, 750};
    static const uint32_t groups[] = {BENCH_COCKTAILS, BENCH_HOT, BENCH_SOFT, BENCH_COCKTAILS};
    bool opened = items_bench_open() && bench_put_group(BENCH_COCKTAILS, "Коктейли") == EVTEST_OK;
    opened = opened && bench_put_group(BENCH_HOT, "Hot drinks") == EVTEST_OK;
    opened = opened && bench_put_group(BENCH_SOFT, "Безалкохолни") == EVTEST_OK;
    for (uint32_t index = 0; index < 4; index++) {
        items_bench_pull(ids[index], index == 0 ? 0 : ids[index - 1u], prices[index], groups[index]);
        opened = opened && items_bench_put_name(ids[index], names[index]) == EVTEST_OK;
    }
    return opened && bench_pull_complete(BENCH_MOJITO, 4) == EVTEST_OK;
}

bool items_bench_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}

items_view items_bench_view(uint32_t key) {
    items_view view;
    memset(&view, 0, sizeof view);
    if (!items_item_view(items_bench_menu(), key, &view)) view.key = UINT32_MAX;
    return view;
}

items_change_info items_bench_change(uint32_t key) {
    items_change_info info;
    memset(&info, 0, sizeof info);
    (void)items_change_of(items_bench_menu(), key, &info);
    return info;
}
