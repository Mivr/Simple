#include <string.h>

#include "systems/money/pos/items/tests/items_bench.h"

pos_change_set bench_change_fact(uint32_t change, uint32_t key, uint8_t kind, uint8_t mask) {
    pos_change_set set = {.change = change, .rev = 1, .key = key, .kind = kind, .mask = mask, .price_cents = 480,
                          .group = BENCH_SOFT};
    if (kind == POS_CHANGE_ADD) {
        set.tax_group = 3;
        set.unit = 4;
    }
    return set;
}

bool bench_change_set_fact(const pos_change_set *set) {
    return items_bench_fold(POS_CHANGE_SET, set, sizeof *set);
}

bool bench_change_set(uint32_t change, uint32_t key, uint8_t kind, uint8_t mask) {
    pos_change_set set = bench_change_fact(change, key, kind, mask);
    return bench_change_set_fact(&set);
}

bool bench_change_named(uint32_t change, const char *name) {
    pos_change_named named = {.change = change};
    bench_copy(named.name, sizeof named.name, name);
    return items_bench_fold(POS_CHANGE_NAMED, &named, sizeof named);
}

bool bench_change_failed(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure failed = {.change = change, .rev = rev};
    bench_copy(failed.reason, sizeof failed.reason, reason);
    return items_bench_fold(POS_CHANGE_FAILED, &failed, sizeof failed);
}

bool bench_change_applied(uint32_t change, uint32_t key, uint32_t pos_id, uint8_t outcome) {
    pos_change_applied applied = {.change = change, .rev = 1, .key = key, .pos_id = pos_id, .outcome = outcome};
    return items_bench_fold(POS_CHANGE_APPLIED, &applied, sizeof applied);
}

bool bench_local_add(uint32_t change, uint32_t key, const char *name) {
    pos_change_set set = bench_change_fact(change, key, POS_CHANGE_ADD, POS_FIELDS_ALL);
    set.price_cents = 450;
    set.tax_group = BENCH_TAX;
    set.unit = BENCH_UNIT;
    return bench_change_set_fact(&set) && bench_change_named(change, name);
}

bool items_bench_category_add(uint32_t change, uint32_t local_key, const char *name) {
    pos_category_change_set set = {.change = change, .rev = 1, .group = POS_GROUP_LOCAL + local_key,
                                   .kind = POS_CHANGE_ADD, .mask = POS_CATEGORY_FIELD_NAME};
    bench_copy(set.name, sizeof set.name, name);
    return items_bench_fold(POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

uint32_t items_bench_outputs(void) {
    return evtest_output_count(&items_bench_kit()->bench);
}

const unsigned char *items_bench_payload(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&items_bench_kit()->bench, index, &head, &payload)) return NULL;
    return payload;
}

uint16_t items_bench_kind(uint32_t index) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!evtest_output(&items_bench_kit()->bench, index, &head, &payload)) return BENCH_NO_KIND;
    return head.kind;
}

pos_rejected items_bench_rejected(uint32_t index) {
    pos_rejected rejected;
    memset(&rejected, 0xFF, sizeof rejected);
    if (items_bench_kind(index) == POS_REJECTED) memcpy(&rejected, items_bench_payload(index), sizeof rejected);
    return rejected;
}

pos_item_set bench_item_set(uint32_t index) {
    pos_item_set set;
    memset(&set, 0xFF, sizeof set);
    if (items_bench_kind(index) == POS_ITEM_SET) memcpy(&set, items_bench_payload(index), sizeof set);
    return set;
}

pos_item_named bench_item_named(uint32_t index) {
    pos_item_named named;
    memset(&named, 0xFF, sizeof named);
    if (items_bench_kind(index) == POS_ITEM_NAMED) memcpy(&named, items_bench_payload(index), sizeof named);
    return named;
}

uint32_t bench_key_of(uint32_t index) {
    pos_key fact = {.key = UINT32_MAX};
    uint16_t kind = items_bench_kind(index);
    if (kind == POS_ITEM_GONE || kind == POS_ITEM_DROPPED) memcpy(&fact, items_bench_payload(index), sizeof fact);
    return fact.key;
}
