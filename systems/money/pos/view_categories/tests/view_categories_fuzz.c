#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/view_categories/tests/view_categories_bench.h"
#include "systems/money/pos/view_categories/tests/view_categories_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 32, TAIL_CAP = 160, STORED_MAX = 12, PAYLOAD_CAP = 256, BIG_PRODUCTS = 400 };

static const uint16_t fact_kinds[] = {POS_ITEM_SET,        POS_ITEM_NAMED,    POS_ITEM_GONE,       POS_ITEM_DROPPED,
                                      POS_GROUP_SET,       POS_GROUP_DROPPED, POS_CHANGE_SET,      POS_CHANGE_NAMED,
                                      POS_CHANGE_APPLIED,  POS_CHANGE_FAILED, POS_REJECTED,        POS_CATEGORY_SET,
                                      POS_CATEGORY_GONE,   POS_CATEGORY_CHANGE_SET, POS_CATEGORY_APPLIED,
                                      POS_CATEGORY_FAILED, POS_CATEGORY_DROPPED};

static const char *const text_pool[] = {"", "gin", "тоник", "номер 39", "\x01\x7F;", "Gin tonic", "q", "ЛИМОН"};
static const uint32_t key_pool[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 17, 999, 0x80000001u, UINT32_MAX};
static const uint32_t group_pool[] = {0, 5, 33, 7, 9, 12, 15, 77, 99, 0x80000000u, 0x80000001u, 0x80000002u, UINT32_MAX};

typedef struct fuzz_case {
    pos_answered_categories answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool agree;
} fuzz_case;

static items_menu small_base;
static items_menu big_base;
static items_menu work;
static vcm_model model;
static bool seeded;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint32_t extreme_id(uint64_t *state) {
    uint64_t choice = next_random(state);
    if (choice % 5u == 0u) return (uint32_t)(choice >> 8);
    return key_pool[(choice >> 3) % (sizeof key_pool / sizeof key_pool[0])];
}

static void put_name(unsigned char *payload, uint32_t offset, uint64_t *state) {
    const char *name = text_pool[next_random(state) % (sizeof text_pool / sizeof text_pool[0])];
    memset(payload + offset, 0, POS_NAME_BYTES);
    memcpy(payload + offset, name, strlen(name));
}

static uint32_t name_offset(uint16_t kind) {
    if (kind == POS_GROUP_SET || kind == POS_ITEM_NAMED || kind == POS_CHANGE_NAMED) return 8;
    if (kind == POS_CHANGE_FAILED || kind == POS_CATEGORY_FAILED) return 8;
    return kind == POS_CATEGORY_CHANGE_SET || kind == POS_CATEGORY_SET ? 16u : 0u;
}

static void fill_record(uint16_t kind, unsigned char *payload, uint32_t bytes, uint64_t *state) {
    memset(payload, 0, bytes);
    for (uint32_t offset = 0; offset + 4u <= bytes && offset < 32u; offset += 4u) {
        if (next_random(state) % 3u != 0u) memcpy(payload + offset, &(uint32_t){extreme_id(state)}, 4);
    }
    for (uint32_t offset = 0; offset < bytes; offset++) {
        if (next_random(state) % 16u == 0u) payload[offset] = (uint8_t)next_random(state);
    }
    if (name_offset(kind) != 0u && next_random(state) % 2u == 0u) put_name(payload, name_offset(kind), state);
}

static void fold_stored(uint64_t *state) {
    static _Alignas(8) unsigned char payload[PAYLOAD_CAP];
    uint16_t kind = fact_kinds[next_random(state) % (sizeof fact_kinds / sizeof fact_kinds[0])];
    const ev_entry *entry = evcat_entry(&pos_catalog, kind);
    const ev_selector *selector = &items_module.selectors[0];
    ev_head head = {.kind = kind, .seq = 1, .time_us = 1};
    require(entry != NULL && entry->fixed_bytes <= sizeof payload);
    fill_record(kind, payload, entry->fixed_bytes, state);
    if (evcat_layout(entry, payload, entry->fixed_bytes) != EVCAT_VALID) return;
    head.len = entry->fixed_bytes;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&work, &head, payload);
    }
}

static bool seed_categories(void) {
    vc_category_spec move = {.change = 3, .rev = 1, .group = VC_COCKTAILS, .order = 6, .kind = POS_CHANGE_UPDATE,
                             .mask = POS_CATEGORY_FIELDS_ALL, .name = "Coctails \x01 XL"};
    vc_category_spec second = {.change = 2, .rev = 1, .group = POS_GROUP_LOCAL + 2u, .order = 3, .kind = POS_CHANGE_ADD,
                               .mask = POS_CATEGORY_FIELDS_ALL, .name = "Закуски"};
    pos_group_id gone = {.group = 99};
    return vc_local_category(1, 1, "Лятно меню") && vc_category_update(&second) && vc_category_failed(2, "Group \x02 refused") &&
           vc_category_update(&move) && vc_group(99, "Old group") && vc_fold(POS_CATEGORY_GONE, &gone, sizeof gone);
}

static bool seed_products(void) {
    vc_change_spec into = {.change = 6, .rev = 1, .key = vc_key_of(30), .kind = POS_CHANGE_UPDATE, .mask = POS_FIELD_GROUP,
                           .group = POS_GROUP_LOCAL + 2u};
    vc_change_spec added = {.change = 7, .rev = 1, .key = 9, .kind = POS_CHANGE_ADD, .mask = POS_FIELDS_ALL, .price_cents = 300,
                            .group = POS_GROUP_LOCAL + 1u, .name = "Ледена вода"};
    pos_put_item deleted = vc_put_of(70, 300, VC_SPECIALS);
    deleted.status = POS_STATUS_DELETED;
    return vc_add_tonic(0) && vc_change(&into) && vc_change(&added) && vc_update(4, 22, POS_FIELD_PRICE, 220) &&
           vc_failed(4, 1, "Item \x02 locked") && vc_put(&deleted, "Old punch") && vc_item(80, -350, VC_SPECIALS, "Summer punch") &&
           vc_pull_complete(75, 1) && vc_item(61, 100, 0, "Loose") && vc_group(77, "");
}

static void seed_small(void) {
    require(vc_listed_menu() && seed_categories() && seed_products());
    memcpy(&small_base, vc_image(), sizeof small_base);
}

static void seed_big(void) {
    require(vc_many_products(BIG_PRODUCTS) && vc_category_listed(VC_COCKTAILS, 3) && vc_local_category(300, 1, "Лятно меню"));
    for (uint32_t number = 0; number < POS_CHANGES_CAP; number++) {
        vc_change_spec spec = {.change = number + 1u, .rev = 1, .key = vc_key_of(1000u + number), .kind = POS_CHANGE_UPDATE,
                               .mask = POS_FIELD_GROUP, .group = POS_GROUP_LOCAL + 1u};
        require(vc_change(&spec));
    }
    memcpy(&big_base, vc_image(), sizeof big_base);
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    if (!seeded) {
        seed_small();
        seed_big();
        seeded = true;
    }
    memcpy(&state, data + 24, sizeof state);
    memcpy(&work, (data[14] & 15u) == 0u ? &big_base : &small_base, sizeof work);
    for (uint8_t record = 0; record < stored; record++) fold_stored(&state);
}

static uint8_t outcome_for(uint16_t tool, uint8_t pick) {
    static const uint8_t writes[] = {POS_OUTCOME_CHANGED,       POS_OUTCOME_UNCHANGED,     POS_OUTCOME_REFUSED,
                                     POS_OUTCOME_DROPPED,       POS_OUTCOME_NOT_REMOVABLE, POS_OUTCOME_BAD_ARGUMENTS,
                                     POS_OUTCOME_BROKEN,        POS_OUTCOME_REFUSED};
    if (tool == POS_TOOL_LIST_CATEGORIES) return pick % 4u == 0u ? POS_OUTCOME_BAD_ARGUMENTS : POS_OUTCOME_READ;
    return writes[pick % 8u];
}

static void aim_at_long_lists(pos_answered_categories *answered, uint8_t pick) {
    answered->call.ticket.tool = POS_TOOL_REMOVE_CATEGORY;
    answered->text_bytes = 0;
    if ((pick & 3u) == 1u) {
        answered->outcome = POS_OUTCOME_NOT_REMOVABLE;
        answered->reason = POS_REMOVE_HOLDING;
        answered->group = VC_COCKTAILS;
    } else {
        answered->outcome = POS_OUTCOME_REFUSED;
        answered->reason = POS_REJECT_CATEGORY_IN_USE;
        answered->group = (pick & 3u) == 2u ? POS_GROUP_LOCAL + 1u : 0u;
    }
}

static void start_answered(fuzz_case *current, const uint8_t *data) {
    static const uint16_t tools[] = {POS_TOOL_LIST_CATEGORIES, POS_TOOL_ADD_CATEGORY,   POS_TOOL_UPDATE_CATEGORY,
                                     POS_TOOL_REMOVE_CATEGORY, POS_TOOL_REMOVE_CATEGORY, POS_TOOL_UPDATE_CATEGORY,
                                     POS_TOOL_ADD_CATEGORY,    POS_TOOL_LIST_PRODUCTS,    POS_TOOL_ADD_PRODUCT,
                                     POS_TOOL_GET_PRODUCT_CHANGE, POS_TOOLS,             159};
    uint16_t tool = tools[data[1] % (sizeof tools / sizeof tools[0])];
    pos_answered_categories *answered = &current->answered;
    *answered = vc_answered(tool, data[2] % 8u < 6u ? outcome_for(tool, data[2] / 8u) : (uint8_t)(data[2] % 10u));
    answered->reason = data[3] % 26u;
    if (answered->outcome == POS_OUTCOME_NOT_REMOVABLE && (data[3] & 0x80u) != 0u) answered->reason = data[3] % 6u;
    answered->other = group_pool[data[5] % (sizeof group_pool / sizeof group_pool[0])];
    answered->group = group_pool[data[6] % (sizeof group_pool / sizeof group_pool[0])];
    if ((data[14] & 15u) == 0u && (data[7] & 3u) != 0u) aim_at_long_lists(answered, data[7]);
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    const char *pool = text_pool[data[11] % (sizeof text_pool / sizeof text_pool[0])];
    memset(current, 0, sizeof *current);
    start_answered(current, data);
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    if ((data[12] & 3u) != 3u) current->tail_bytes = 0;
    if ((data[12] & 3u) == 2u) {
        current->tail_bytes = (uint32_t)strlen(pool);
        memcpy(current->tail, pool, current->tail_bytes);
    }
    current->agree = (data[13] & 7u) != 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[16] | (data[17] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
}

static bool text_agrees(const fuzz_case *current, core_str_t shown, bool is_error, bool scratch) {
    vcm_input input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes, .menu = &work,
                      .scratch = scratch};
    vcm_render(&model, &input);
    if (model.is_error != is_error || model.used != shown.len) return false;
    return model.used == 0u || memcmp(model.text, shown.ptr, model.used) == 0;
}

static void check_direct(const fuzz_case *current, bool with_scratch) {
    core_str_t shown;
    bool is_error = false;
    vc_direct_input input = {.answered = &current->answered, .tail = current->tail, .tail_bytes = current->tail_bytes,
                             .menu = &work, .with_scratch = with_scratch};
    const vc_direct_run *run = vc_direct(&input);
    const ev_entry *entry = evcat_entry(&pos_catalog, POS_CALL_REPLY);
    require(run->reserves == 1u && run->commits == 1u && run->reserved_kind == POS_CALL_REPLY);
    require(entry != NULL && evcat_layout(entry, run->bytes, run->reserved_bytes) == EVCAT_VALID);
    require(vc_direct_text(run, &shown, &is_error));
    require(text_agrees(current, shown, is_error, with_scratch));
}

static void check_kit(const fuzz_case *current) {
    core_str_t shown;
    bool is_error = false;
    require(vc_reset());
    require(evtest_kit_preset(vc_kit(), "pos.menu", &work, sizeof work) == EVTEST_OK);
    require(vc_deliver(&current->answered, current->tail, current->tail_bytes) == EVTEST_OK);
    require(vc_rendered(&shown, &is_error));
    require(text_agrees(current, shown, is_error, true));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    prepare(data);
    start_case(&current, data, size);
    check_direct(&current, (data[14] & 0xC0u) != 0xC0u);
    if (current.agree && (data[14] & 0x70u) == 0x70u) check_kit(&current);
    return 0;
}
