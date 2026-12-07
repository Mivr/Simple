#include <stdio.h>
#include <string.h>

#include "systems/money/pos/changes/tests/changes_bench.h"

enum { AREA_BYTES = 65536, STEP_BYTES = 16384, JOURNAL_BYTES = 8388608, MICROSECONDS = 1000000 };

static _Alignas(8) unsigned char area[AREA_BYTES];
static _Alignas(8) unsigned char journal[JOURNAL_BYTES];
static items_state instance_state;
static items_state image;
static evtest_kit kit;
static uint16_t refusing;

static void refuser_on_record(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)payload;
    if (refusing != 0 && head->kind == refusing) (void)ev_reserve(out, POS_PUT_ITEM, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = POS_CHANGE_APPLIED, .least = sizeof(pos_change_applied), .entry = &pos_change_applied_entry, .handle = refuser_on_record},
    {.kind = POS_CHANGE_FAILED, .least = sizeof(pos_failure), .entry = &pos_change_failed_entry, .handle = refuser_on_record},
    {.kind = POS_CHANGE_SET, .least = sizeof(pos_change_set), .entry = &pos_change_set_entry, .handle = refuser_on_record},
    {.kind = POS_CATEGORY_APPLIED, .least = sizeof(pos_category_applied), .entry = &pos_category_applied_entry,
     .handle = refuser_on_record},
    {.kind = POS_CATEGORY_FAILED, .least = sizeof(pos_failure), .entry = &pos_category_failed_entry, .handle = refuser_on_record},
    {.kind = POS_CATEGORY_CHANGE_SET, .least = sizeof(pos_category_change_set), .entry = &pos_category_change_set_entry,
     .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "pos.refuser", .handlers = refuser_handlers, .handler_count = 6};

static const ev_instance instances[] = {
    {.module = &items_module, .state = &instance_state, .state_bytes = sizeof instance_state},
    {.module = &changes_module},
    {.module = &refuser_module},
};

static const ev_subsystem subsystem = {.name = "pos", .catalog = &pos_catalog, .instances = instances, .instance_count = 3};

static const ev_kind_ref inputs[] = {
    {POS_PUT_ITEM, &pos_put_item_entry},
    {POS_PUT_ITEM_NAME, &pos_put_item_name_entry},
    {POS_PUT_GROUP, &pos_put_group_entry},
    {POS_PULL_COMPLETE, &pos_pull_complete_entry},
    {POS_PUT_CATEGORY, &pos_put_category_entry},
    {POS_PUT_CATEGORY_NAME, &pos_put_category_name_entry},
    {POS_CATEGORIES_COMPLETE, &pos_categories_complete_entry},
    {POS_CHANGE_DONE, &pos_change_done_entry},
    {POS_CHANGE_REFUSED, &pos_change_refused_entry},
    {POS_CATEGORY_DONE, &pos_category_done_entry},
    {POS_CATEGORY_REFUSED, &pos_category_refused_entry},
    {POS_REQUEST_ADD, &pos_request_add_entry},
    {POS_REQUEST_CHANGE, &pos_request_change_entry},
    {POS_REQUEST_CATEGORY_ADD, &pos_request_category_add_entry},
    {POS_REQUEST_CATEGORY_CHANGE, &pos_request_category_change_entry},
    {POS_REQUEST_CATEGORY_DISCARD, &pos_request_category_discard_entry},
};

bool changes_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &subsystem, .module = "pos.changes", .area = area,
                            .area_bytes = sizeof area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = STEP_BYTES,
                               .inputs = inputs, .input_count = sizeof inputs / sizeof inputs[0]};
    refusing = 0;
    memset(&image, 0, sizeof image);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *changes_bench_kit(void) {
    return &kit;
}

const items_menu *bench_menu(void) {
    return &instance_state.menu;
}

items_menu *changes_bench_image(void) {
    return &image.menu;
}

bool changes_bench_preset_image(void) {
    return evtest_kit_preset(&kit, "pos.menu", &image.menu, sizeof image.menu) == EVTEST_OK;
}

void changes_bench_refusing(uint16_t kind) {
    refusing = kind;
}

evtest_rc bench_step(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = (int64_t)BENCH_NOW * MICROSECONDS,
                          .stored = true};
    return evtest_kit_step(&kit, &event);
}

bool changes_bench_fold(uint16_t kind, const void *payload, uint32_t bytes) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = (int64_t)BENCH_NOW * MICROSECONDS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event) == EVTEST_OK;
}

void changes_bench_copy(char *field, size_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

bool changes_bench_is(core_str_t text, const char *expected) {
    size_t length = strlen(expected);
    return text.len == length && (length == 0 || memcmp(text.ptr, expected, length) == 0);
}

call_request changes_bench_call(uint16_t tool) {
    call_request call = {.ticket = {.conn = 7, .person = 3, .tool = tool, .caller = CALL_CALLER_PERSON}, .starts = 1,
                         .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    return call;
}

pos_put_item changes_bench_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item put = {.pos_id = pos_id, .prev_pos_id = prev_pos_id, .price_cents = price_cents, .tax_group = BENCH_TAX,
                        .unit = BENCH_UNIT};
    char inv[32];
    put.groups[0] = group;
    put.n_groups = group == 0 ? 0 : 1;
    (void)snprintf(inv, sizeof inv, "BAR-%u", (unsigned)pos_id);
    changes_bench_copy(put.inv, sizeof put.inv, inv);
    return put;
}

evtest_rc changes_bench_put_item(const pos_put_item *put) {
    return bench_step(POS_PUT_ITEM, put, sizeof *put);
}

evtest_rc changes_bench_put_name(uint32_t pos_id, const char *name) {
    pos_put_name put = {.pos_id = pos_id};
    changes_bench_copy(put.name, sizeof put.name, name);
    return bench_step(POS_PUT_ITEM_NAME, &put, sizeof put);
}

evtest_rc changes_bench_put_group(uint32_t group, const char *name) {
    pos_group put = {.group = group};
    changes_bench_copy(put.name, sizeof put.name, name);
    return bench_step(POS_PUT_GROUP, &put, sizeof put);
}

evtest_rc changes_bench_pull_complete(uint32_t last_pos_id, uint32_t count) {
    pos_pull_complete done = {.last_pos_id = last_pos_id, .count = count};
    return bench_step(POS_PULL_COMPLETE, &done, sizeof done);
}

void changes_bench_pull(const bench_row *row) {
    pos_put_item put = changes_bench_item(row->pos_id, row->prev_pos_id, row->price_cents, row->group);
    (void)changes_bench_put_item(&put);
    (void)changes_bench_put_name(row->pos_id, row->name);
}

bool bench_open_menu(void) {
    bool opened = changes_bench_open() && changes_bench_put_group(BENCH_COCKTAILS, "Коктейли") == EVTEST_OK;
    opened = opened && changes_bench_put_group(BENCH_HOT, "Hot drinks") == EVTEST_OK;
    opened = opened && changes_bench_put_group(BENCH_SOFT, "Безалкохолни") == EVTEST_OK;
    changes_bench_pull(&(bench_row){BENCH_GIN, 0, 650, BENCH_COCKTAILS, "Gin tonic"});
    changes_bench_pull(&(bench_row){BENCH_ESPRESSO, BENCH_GIN, 200, BENCH_HOT, "Espresso"});
    changes_bench_pull(&(bench_row){BENCH_LEMONADE, BENCH_ESPRESSO, 400, BENCH_SOFT, "Лимонада"});
    changes_bench_pull(&(bench_row){BENCH_MOJITO, BENCH_LEMONADE, 750, BENCH_COCKTAILS, "Мохито"});
    return opened && changes_bench_pull_complete(BENCH_MOJITO, 4) == EVTEST_OK;
}

const items_view *bench_view(uint32_t key) {
    static items_view shown;
    memset(&shown, 0, sizeof shown);
    if (!items_item_view(bench_menu(), key, &shown)) shown.key = UINT32_MAX;
    return &shown;
}

const items_change_info *bench_change(uint32_t key) {
    static items_change_info info;
    memset(&info, 0, sizeof info);
    (void)items_change_of(bench_menu(), key, &info);
    return &info;
}

const items_category_info *bench_category(uint32_t group) {
    static items_category_info info;
    memset(&info, 0, sizeof info);
    if (!items_category_describe(bench_menu(), group, &info)) info.group = UINT32_MAX;
    return &info;
}

uint32_t changes_bench_key(uint32_t pos_id) {
    return items_key_of_pos_id(bench_menu(), pos_id);
}
