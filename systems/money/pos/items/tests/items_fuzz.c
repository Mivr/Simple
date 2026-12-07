#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "systems/money/pos/items/tests/items_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { INPUT_KINDS = 4 };

static const uint16_t inputs[INPUT_KINDS] = {POS_PUT_ITEM, POS_PUT_ITEM_NAME, POS_PUT_GROUP, POS_PULL_COMPLETE};
static const uint16_t commands[INPUT_KINDS] = {POS_COMMAND_PUT_ITEM, POS_COMMAND_PUT_ITEM_NAME, POS_COMMAND_PUT_GROUP,
                                               POS_COMMAND_PULL_COMPLETE};

static fuzz_model model;
static items_menu before;
static _Alignas(8) unsigned char input_bytes[128];
static uint32_t keys[POS_ITEMS_CAP];

static uint32_t put_item(const uint8_t *record) {
    pos_put_item put = {.pos_id = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)),
                        .prev_pos_id = record[14] % 4u == 0 ? 0 : items_fuzz_extreme((uint8_t)(record[1] >> 3),
                                                                                   items_fuzz_word(record + 6)),
                        .price_cents = (int32_t)items_fuzz_word(record + 10), .tax_group = record[14],
                        .unit = (uint32_t)record[14] >> 4, .n_groups = (uint8_t)(record[14] % 6u),
                        .status = (uint8_t)(record[15] % 3u), .forbid = (uint8_t)((record[15] >> 2) % 3u),
                        .flags = (uint8_t)((record[15] >> 4) & 0x0Fu)};
    for (uint32_t index = 0; index < POS_ITEM_GROUPS && index < put.n_groups; index++) {
        put.groups[index] = fuzz_group((uint8_t)(record[15] >> index), items_fuzz_word(record + 10) >> (index * 8u));
    }
    items_fuzz_text(put.inv, sizeof put.inv, (uint8_t)(record[14] >> 5));
    memcpy(input_bytes, &put, sizeof put);
    return sizeof put;
}

static uint32_t put_name(const uint8_t *record) {
    pos_put_name put = {.pos_id = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)), .flags = (uint8_t)(record[15] & 3u)};
    items_fuzz_text(put.name, sizeof put.name, record[14]);
    memcpy(input_bytes, &put, sizeof put);
    return sizeof put;
}

static uint32_t put_group(const uint8_t *record) {
    pos_group put = {.group = fuzz_group(record[1], items_fuzz_word(record + 2)), .flags = (uint8_t)(record[15] & 9u)};
    items_fuzz_text(put.name, sizeof put.name, record[14]);
    memcpy(input_bytes, &put, sizeof put);
    return sizeof put;
}

static uint32_t pull_complete(const uint8_t *record) {
    pos_pull_complete done = {.last_pos_id = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)), .count = record[14] % 3u};
    memcpy(input_bytes, &done, sizeof done);
    return sizeof done;
}

static uint32_t build_input(uint32_t choice, const uint8_t *record) {
    memset(input_bytes, 0, sizeof input_bytes);
    if (choice == 0) return put_item(record);
    if (choice == 1) return put_name(record);
    return choice == 2 ? put_group(record) : pull_complete(record);
}

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < items_module.handler_count; index++) {
        if (items_module.handlers[index].kind == kind) return &items_module.handlers[index];
    }
    return NULL;
}

static uint32_t allowed(const ev_handler *handler, uint16_t kind) {
    for (uint32_t index = 0; index < handler->emit_count; index++) {
        if (handler->emits[index].kind == kind) return handler->emits[index].most;
    }
    return 0;
}

static uint32_t count_kind(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < items_bench_outputs(); index++) count += items_bench_kind(index) == kind ? 1u : 0u;
    return count;
}

static void check_output(const ev_handler *handler, uint32_t choice, uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    items_fuzz_require(evtest_output(&items_bench_kit()->bench, index, &head, &payload) && payload != NULL);
    const ev_entry *entry = evcat_entry(&pos_catalog, head.kind);
    items_fuzz_require(entry != NULL && count_kind(head.kind) <= allowed(handler, head.kind));
    items_fuzz_require(evcat_layout(entry, payload, head.len) == EVCAT_VALID);
    items_fuzz_require(evcat_values(entry, payload, head.len) == EVCAT_VALID);
    if (head.kind == POS_REJECTED) items_fuzz_require(items_bench_rejected(index).command == commands[choice]);
    fuzz_model_apply(&model, head.kind, payload);
}

static bool refused_bad(void) {
    for (uint32_t index = 0; index < items_bench_outputs(); index++) {
        if (items_bench_kind(index) == POS_REJECTED && items_bench_rejected(index).reason == POS_REJECT_BAD_COMMAND) return true;
    }
    return false;
}

static uint32_t expected_run(uint32_t choice, uint32_t *expected) {
    pos_put_item put;
    pos_pull_complete done;
    if (choice == 3) {
        memcpy(&done, input_bytes, sizeof done);
        uint32_t bounds[2] = {done.last_pos_id, UINT32_MAX};
        return done.count == 0 ? 0 : fuzz_model_gone_run(&model, bounds, ITEMS_GONE_PER_PULL, expected);
    }
    memcpy(&put, input_bytes, sizeof put);
    if (choice != 0 || refused_bad() || put.prev_pos_id >= put.pos_id) return 0;
    uint32_t bounds[2] = {put.prev_pos_id, put.pos_id - 1u};
    return fuzz_model_gone_run(&model, bounds, ITEMS_GONE_PER_PUT, expected);
}

static void check_gone_run(uint32_t choice) {
    static uint32_t expected[ITEMS_GONE_PER_PULL];
    uint32_t count = expected_run(choice, expected);
    items_fuzz_require(count_kind(POS_ITEM_GONE) == count);
    for (uint32_t index = 0; index < count; index++) {
        items_fuzz_require(items_bench_kind(index) == POS_ITEM_GONE && bench_key_of(index) == expected[index]);
    }
}

static void deliver(const uint8_t *record) {
    uint32_t choice = record[0] % INPUT_KINDS;
    uint32_t length = build_input(choice, record);
    evtest_event event = {.kind = inputs[choice], .len = length, .payload = input_bytes};
    evtest_rc stepped = evtest_kit_step(items_bench_kit(), &event);
    items_fuzz_require(stepped == EVTEST_OK || stepped == EVTEST_INVALID);
    if (stepped != EVTEST_OK) return;
    const ev_handler *handler = handler_of(inputs[choice]);
    items_fuzz_require(handler != NULL);
    if (model.exact) check_gone_run(choice);
    for (uint32_t index = 0; index < items_bench_outputs(); index++) check_output(handler, choice, index);
}

static void read_items(const items_menu *menu) {
    static items_view view;
    items_query query = {.include_retired = true, .search = core_str_from_cstr("a")};
    size_t count = items_list(menu, &query, keys, POS_ITEMS_CAP);
    for (size_t index = 0; index < count; index++) {
        items_fuzz_require(items_item_view(menu, keys[index], &view));
        items_fuzz_require(view.name.len < POS_NAME_BYTES && view.inv.len < POS_INV_BYTES);
        items_fuzz_require(view.n_groups <= POS_ITEM_GROUPS);
    }
}

static void read_groups(const items_menu *menu) {
    static items_group_info info;
    static items_category_info category;
    size_t count = items_group_list(menu, keys, POS_GROUPS_CAP);
    for (size_t index = 0; index < count; index++) {
        items_fuzz_require(items_group_describe(menu, keys[index], &info));
        items_fuzz_require(items_category_describe(menu, keys[index], &category));
        items_fuzz_require(info.name.len < POS_NAME_BYTES && category.stand_name.len < POS_STAND_BYTES);
    }
}

static void read_changes(const items_menu *menu) {
    static items_change_info info;
    uint32_t waiting = 0, failed = 0;
    size_t count = items_changes(menu, keys, POS_CHANGES_CAP);
    for (size_t index = 0; index < count; index++) items_fuzz_require(items_change_get(menu, keys[index], &info));
    items_change_counts(menu, &waiting, &failed);
    items_fuzz_require(waiting + failed <= count);
    items_category_change_counts(menu, &waiting, &failed);
    items_fuzz_require(waiting + failed <= POS_GROUPS_CAP);
}

static void check_state(void) {
    fuzz_counts_check(items_bench_menu());
    fuzz_model_check(&model, items_bench_menu());
    read_items(items_bench_menu());
    read_groups(items_bench_menu());
    read_changes(items_bench_menu());
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < FUZZ_HEADER_BYTES) return 0;
    size_t records = data[0] % (FUZZ_RECORDS_MAX + 1u);
    size_t available = (size - FUZZ_HEADER_BYTES) / FUZZ_RECORD_BYTES;
    if (records > available) records = available;
    size_t steps = available - records < FUZZ_INPUTS_MAX ? available - records : FUZZ_INPUTS_MAX;
    items_fuzz_model_reset(&model);
    items_fuzz_require(items_bench_open());
    const uint8_t *record = data + FUZZ_HEADER_BYTES;
    for (size_t index = 0; index < records; index++, record += FUZZ_RECORD_BYTES) items_fuzz_fold_record(&model, record);
    check_state();
    for (size_t index = 0; index < steps; index++, record += FUZZ_RECORD_BYTES) deliver(record);
    check_state();
    memcpy(&before, items_bench_menu(), sizeof before);
    items_fuzz_require(evtest_kit_refold(items_bench_kit()) == EVTEST_OK);
    items_fuzz_require(memcmp(&before, items_bench_menu(), sizeof before) == 0);
    return 0;
}
