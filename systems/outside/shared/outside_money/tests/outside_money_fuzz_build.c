#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/shared/outside_money/tests/outside_money_fuzz.h"

static const uint32_t numbers[8] = {0, 1, 2, 3, 4, 5, 6, UINT32_MAX};
static const uint32_t groups[8] = {0, BENCH_HOT, BENCH_SOFT, BENCH_NEW_GROUP, 0x80000000u, 0x80000001u, 0x80000002u, UINT32_MAX};

int64_t outside_money_fuzz_extreme(uint8_t selector) {
    static const int64_t extremes[14] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1830000000, 1830003600, 1829913600,
                                         INT64_MAX - 1, INT64_MAX, 7200, 86399, 946684800, 3155760000};
    int64_t end = eutime_night_start_utc(MONEY_NIGHT_MAX + 1, OUTSIDE_MONEY_UTC_OFFSET_S);
    if (selector % 16u == 14u) return end - 1;
    if (selector % 16u == 15u) return end;
    return extremes[selector % 16u];
}

static void text(char *place, size_t cap, uint8_t selector) {
    size_t length = selector % (cap + 1u);
    memset(place, 0, cap);
    memset(place, 'a' + selector % 3, length);
}

static uint32_t build_group(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    pos_group group = {.group = groups[record[1] % 8u], .flags = record[2] % 3u};
    pos_group_id dropped = {.group = groups[record[1] % 8u], .reserved = record[2] == 255u ? 1u : 0u};
    text(group.name, sizeof group.name, record[3]);
    if (kind == OUTSIDE_FOREIGN_POS_GROUP_SET) memcpy(payload, &group, sizeof group);
    if (kind == OUTSIDE_FOREIGN_POS_GROUP_SET) return sizeof group;
    memcpy(payload, &dropped, sizeof dropped);
    return sizeof dropped;
}

static uint32_t build_change(const uint8_t *record, unsigned char *payload) {
    pos_change_set set = {.change = numbers[record[1] % 8u], .rev = record[2], .key = numbers[record[3] % 8u],
                          .price_cents = (int32_t)record[2] * 10 - 100, .group = groups[record[4] % 8u], .tax_group = record[3],
                          .unit = record[4], .kind = record[5] % 3u, .mask = record[6] % 17u, .forbid = record[7] % 2u};
    memcpy(payload, &set, sizeof set);
    return sizeof set;
}

static uint32_t build_texts(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    pos_change_named named = {.change = numbers[record[1] % 8u]};
    pos_failure failure = {.change = numbers[record[1] % 8u], .rev = record[2]};
    text(named.name, sizeof named.name, record[3]);
    text(failure.reason, sizeof failure.reason, record[3]);
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_NAMED) memcpy(payload, &named, sizeof named);
    else memcpy(payload, &failure, sizeof failure);
    return kind == OUTSIDE_FOREIGN_POS_CHANGE_NAMED ? (uint32_t)sizeof named : (uint32_t)sizeof failure;
}

static uint32_t build_applied(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    pos_change_applied product = {.change = numbers[record[1] % 8u], .rev = record[2], .key = numbers[record[3] % 8u],
                                  .pos_id = record[4], .outcome = record[5] % 4u};
    pos_category_applied category = {.change = numbers[record[1] % 8u], .rev = record[2], .group = groups[record[3] % 8u],
                                     .pos_group = groups[record[4] % 8u], .outcome = record[5] % 4u};
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_APPLIED) memcpy(payload, &product, sizeof product);
    else memcpy(payload, &category, sizeof category);
    return kind == OUTSIDE_FOREIGN_POS_CHANGE_APPLIED ? (uint32_t)sizeof product : (uint32_t)sizeof category;
}

static uint32_t build_category(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    pos_category_set set = {.group = groups[record[1] % 8u], .order = (int32_t)record[2] * 40 - 5000, .stand = record[3],
                            .flags = record[4] % 32u};
    pos_category_change_set change = {.change = numbers[record[1] % 8u], .rev = record[2], .group = groups[record[3] % 8u],
                                      .order = (uint16_t)(record[4] * 40u), .kind = record[5] % 3u, .mask = record[6] % 4u};
    text(set.stand_name, sizeof set.stand_name, record[5]);
    text(change.name, sizeof change.name, record[7]);
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_SET) memcpy(payload, &set, sizeof set);
    else memcpy(payload, &change, sizeof change);
    return kind == OUTSIDE_FOREIGN_POS_CATEGORY_SET ? (uint32_t)sizeof set : (uint32_t)sizeof change;
}

static uint8_t mostly_below(uint8_t value, uint8_t bound) {
    return value == 255u ? value : (uint8_t)(value % bound);
}

static uint32_t build_item(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    pos_item_set set = {.key = numbers[record[1] % 8u], .pos_id = record[2], .price_cents = (int32_t)record[3] * 10,
                        .groups = {BENCH_HOT}, .n_groups = mostly_below(record[3], 5u), .status = mostly_below(record[4], 2u),
                        .forbid = mostly_below(record[5], 2u), .flags = mostly_below(record[6], 135u)};
    pos_key key = {.key = numbers[record[1] % 8u], .reserved = record[2] == 255u ? 1u : 0u};
    text(set.inv, sizeof set.inv, record[7]);
    if (kind == OUTSIDE_FOREIGN_POS_ITEM_SET) memcpy(payload, &set, sizeof set);
    else memcpy(payload, &key, sizeof key);
    return kind == OUTSIDE_FOREIGN_POS_ITEM_SET ? (uint32_t)sizeof set : (uint32_t)sizeof key;
}

static bool is_grouping(uint16_t kind) {
    return kind == OUTSIDE_FOREIGN_POS_GROUP_SET || kind == OUTSIDE_FOREIGN_POS_GROUP_DROPPED ||
           kind == OUTSIDE_FOREIGN_POS_CATEGORY_GONE || kind == OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED;
}

static uint32_t build_pos(uint16_t kind, const uint8_t *record, unsigned char *payload) {
    if (is_grouping(kind)) return build_group(kind, record, payload);
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_SET) return build_change(record, payload);
    if (kind == OUTSIDE_FOREIGN_POS_CHANGE_APPLIED || kind == OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED) {
        return build_applied(kind, record, payload);
    }
    if (kind == OUTSIDE_FOREIGN_POS_CATEGORY_SET || kind == OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET) {
        return build_category(kind, record, payload);
    }
    return build_texts(kind == OUTSIDE_FOREIGN_POS_CHANGE_NAMED ? kind : OUTSIDE_FOREIGN_POS_CHANGE_FAILED, record, payload);
}

fuzz_record outside_money_fuzz_build(const uint8_t *record, unsigned char *payload) {
    fuzz_record built = {.kind = outside_money_bench_kind(record[0])};
    memset(payload, 0, FUZZ_PAYLOAD_BYTES);
    if (built.kind >= OUTSIDE_FOREIGN_POS_ITEM_SET) built.length = build_item(built.kind, record, payload);
    else if (built.kind <= OUTSIDE_FOREIGN_POS_CATEGORY_DROPPED) built.length = build_pos(built.kind, record, payload);
    else built = fuzz_build_money(built.kind, record, payload);
    return built;
}
