#include <stdlib.h>
#include <string.h>

#include "systems/money/pos/items/tests/items_fuzz.h"

typedef uint32_t (*fuzz_builder)(const uint8_t *record, unsigned char *payload);

static _Alignas(8) unsigned char payload_bytes[512];

void items_fuzz_require(bool holds) {
    if (!holds) abort();
}

uint32_t items_fuzz_word(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

uint32_t items_fuzz_extreme(uint8_t selector, uint32_t raw) {
    switch (selector % 5u) {
    case 0: return raw % 8u;
    case 1: return POS_ITEMS_CAP - 1u + raw % 3u;
    case 2: return UINT32_MAX - raw % 3u;
    case 3: return raw;
    default: return raw % 600u;
    }
}

uint32_t fuzz_group(uint8_t selector, uint32_t raw) {
    switch (selector % 4u) {
    case 0: return raw % 12u;
    case 1: return POS_GROUP_LOCAL + raw % 4u;
    case 2: return UINT32_MAX - raw % 2u;
    default: return raw;
    }
}

void items_fuzz_text(char *field, size_t bytes, uint8_t selector) {
    static const char *const texts[] = {"", "Gin tonic", "Боза", "BAR-1", "CLUB-2", "club-2", "\xF8\x88\x80\x80"};
    memset(field, 0, bytes);
    if (selector % 8u == 7u) {
        memset(field, 'A', bytes - 1u);
        return;
    }
    size_t length = strlen(texts[selector % 8u]);
    memcpy(field, texts[selector % 8u], length < bytes ? length : bytes - 1u);
}

static uint32_t item_set(const uint8_t *record, unsigned char *payload) {
    pos_item_set set = {.key = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)),
                        .pos_id = items_fuzz_extreme((uint8_t)(record[1] >> 3), items_fuzz_word(record + 6)),
                        .price_cents = (int32_t)items_fuzz_word(record + 10), .tax_group = record[14],
                        .unit = (uint32_t)record[14] >> 4, .n_groups = (uint8_t)(record[14] % 7u),
                        .status = (uint8_t)(record[15] % 3u), .forbid = (uint8_t)((record[15] >> 2) % 3u),
                        .flags = (uint8_t)(record[15] & (POS_FLAG_INV_CUT | POS_FLAG_GROUPS_CUT | POS_FLAG_OUTSIDE))};
    for (uint32_t index = 0; index < POS_ITEM_GROUPS && index < set.n_groups; index++) {
        set.groups[index] = fuzz_group((uint8_t)(record[15] >> index), items_fuzz_word(record + 10) >> (index * 8u));
    }
    items_fuzz_text(set.inv, sizeof set.inv, (uint8_t)(record[14] >> 5));
    memcpy(payload, &set, sizeof set);
    return sizeof set;
}

static uint32_t item_named(const uint8_t *record, unsigned char *payload) {
    pos_item_named named = {.key = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)),
                            .flags = (uint8_t)(record[15] & (POS_FLAG_NAME_CUT | POS_FLAG_OUTSIDE))};
    items_fuzz_text(named.name, sizeof named.name, record[14]);
    memcpy(payload, &named, sizeof named);
    return sizeof named;
}

static uint32_t item_key(const uint8_t *record, unsigned char *payload) {
    pos_key key = {.key = items_fuzz_extreme(record[1], items_fuzz_word(record + 2))};
    memcpy(payload, &key, sizeof key);
    return sizeof key;
}

static uint32_t group_set(const uint8_t *record, unsigned char *payload) {
    pos_group group = {.group = fuzz_group(record[1], items_fuzz_word(record + 2)),
                       .flags = (uint8_t)(record[15] & POS_FLAG_NAME_CUT)};
    items_fuzz_text(group.name, sizeof group.name, record[14]);
    memcpy(payload, &group, sizeof group);
    return sizeof group;
}

static uint32_t group_id(const uint8_t *record, unsigned char *payload) {
    pos_group_id group = {.group = fuzz_group(record[1], items_fuzz_word(record + 2))};
    memcpy(payload, &group, sizeof group);
    return sizeof group;
}

static uint32_t change_set(const uint8_t *record, unsigned char *payload) {
    pos_change_set set = {.change = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)), .rev = record[14] % 3u,
                          .key = items_fuzz_extreme((uint8_t)(record[1] >> 3), items_fuzz_word(record + 6)),
                          .price_cents = (int32_t)items_fuzz_word(record + 10),
                          .group = fuzz_group(record[15], items_fuzz_word(record + 10)), .tax_group = record[14],
                          .unit = (uint32_t)record[14] >> 4, .kind = (uint8_t)(record[15] % 3u),
                          .mask = (uint8_t)((record[15] >> 2) & 0x1Fu), .forbid = (uint8_t)((record[14] >> 6) % 3u)};
    memcpy(payload, &set, sizeof set);
    return sizeof set;
}

static uint32_t change_named(const uint8_t *record, unsigned char *payload) {
    pos_change_named named = {.change = items_fuzz_extreme(record[1], items_fuzz_word(record + 2))};
    items_fuzz_text(named.name, sizeof named.name, record[14]);
    memcpy(payload, &named, sizeof named);
    return sizeof named;
}

static uint32_t change_applied(const uint8_t *record, unsigned char *payload) {
    pos_change_applied applied = {.change = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)), .rev = record[14] % 3u,
                                  .key = items_fuzz_extreme((uint8_t)(record[1] >> 3), items_fuzz_word(record + 6)),
                                  .pos_id = items_fuzz_extreme(record[15], items_fuzz_word(record + 10)),
                                  .outcome = (uint8_t)((record[14] >> 4) % 3u)};
    memcpy(payload, &applied, sizeof applied);
    return sizeof applied;
}

static uint32_t failure(const uint8_t *record, unsigned char *payload) {
    pos_failure failed = {.change = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)), .rev = record[14] % 3u};
    items_fuzz_text(failed.reason, sizeof failed.reason, record[15]);
    memcpy(payload, &failed, sizeof failed);
    return sizeof failed;
}

static uint32_t rejected(const uint8_t *record, unsigned char *payload) {
    pos_rejected fact = {.command = (uint16_t)(POS_COMMAND_FIRST + record[14] % 16u), .reason = record[15],
                         .key = items_fuzz_word(record + 2), .other = items_fuzz_word(record + 6),
                         .change = items_fuzz_word(record + 10), .pos_id = UINT32_MAX};
    memcpy(payload, &fact, sizeof fact);
    return sizeof fact;
}

static uint32_t category_set(const uint8_t *record, unsigned char *payload) {
    pos_category_set set = {.group = fuzz_group(record[1], items_fuzz_word(record + 2)),
                            .order = (int32_t)items_fuzz_word(record + 6), .stand = items_fuzz_word(record + 10),
                            .flags = (uint8_t)(record[15] & 0x1Fu)};
    items_fuzz_text(set.stand_name, sizeof set.stand_name, record[14]);
    memcpy(payload, &set, sizeof set);
    return sizeof set;
}

static uint32_t category_change_set(const uint8_t *record, unsigned char *payload) {
    pos_category_change_set set = {.change = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)), .rev = record[14] % 3u,
                                   .group = fuzz_group(record[15], items_fuzz_word(record + 6)),
                                   .order = (uint16_t)items_fuzz_word(record + 10), .kind = (uint8_t)(record[15] % 3u),
                                   .mask = (uint8_t)((record[15] >> 2) & 7u)};
    items_fuzz_text(set.name, sizeof set.name, (uint8_t)(record[14] >> 2));
    memcpy(payload, &set, sizeof set);
    return sizeof set;
}

static uint32_t category_applied(const uint8_t *record, unsigned char *payload) {
    pos_category_applied applied = {.change = items_fuzz_extreme(record[1], items_fuzz_word(record + 2)),
                                    .rev = record[14] % 3u, .group = fuzz_group(record[15], items_fuzz_word(record + 6)),
                                    .pos_group = fuzz_group((uint8_t)(record[15] >> 2), items_fuzz_word(record + 10)),
                                    .outcome = (uint8_t)((record[14] >> 4) % 3u)};
    memcpy(payload, &applied, sizeof applied);
    return sizeof applied;
}

static const uint16_t kinds[FUZZ_KINDS] = {
    POS_ITEM_SET,      POS_ITEM_NAMED,       POS_ITEM_GONE,      POS_ITEM_DROPPED,        POS_GROUP_SET,
    POS_GROUP_DROPPED, POS_CHANGE_SET,       POS_CHANGE_NAMED,   POS_CHANGE_APPLIED,      POS_CHANGE_FAILED,
    POS_REJECTED,      POS_CATEGORY_SET,     POS_CATEGORY_GONE,  POS_CATEGORY_CHANGE_SET, POS_CATEGORY_APPLIED,
    POS_CATEGORY_FAILED, POS_CATEGORY_DROPPED,
};

static const fuzz_builder builders[FUZZ_KINDS] = {
    item_set,  item_named,   item_key,       item_key, group_set,    group_id,  change_set,          change_named,
    change_applied, failure, rejected,       category_set, group_id, category_change_set, category_applied, failure,
    group_id,
};

void items_fuzz_fold_record(fuzz_model *model, const uint8_t *record) {
    uint32_t choice = record[0] % FUZZ_KINDS;
    memset(payload_bytes, 0, sizeof payload_bytes);
    uint32_t length = builders[choice](record, payload_bytes);
    evtest_event event = {.kind = kinds[choice], .len = length, .payload = payload_bytes, .stored = true};
    evtest_rc folded = evtest_kit_fold(items_bench_kit(), &event);
    items_fuzz_require(folded == EVTEST_OK || folded == EVTEST_INVALID);
    if (folded == EVTEST_OK) fuzz_model_apply(model, kinds[choice], payload_bytes);
}
