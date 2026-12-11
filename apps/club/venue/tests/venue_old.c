#include <string.h>

#include "apps/club/venue/tests/venue_old.h"
#include "systems/club/d1/d1wire/src/d1wire_internal.h"
#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/viva/vivawire/vivawire.h"

enum { NOW_UTC = 1800000000 };

typedef struct old_pair {
    const char *key;
    core_str_t value;
} old_pair;

typedef struct old_table {
    const old_pair *pairs;
    size_t count;
} old_table;

static const char *const icash_keys[5] = {"ICASH_DOOR_REGISTERS", "ICASH_BAR_REGISTERS", "ICASH_CASH_PAY_TYPES",
                                          "ICASH_CARD_PAY_TYPES", "ICASH_TIP_ITEMS"};
static const char *const brand_keys[OLD_BRANDS] = {"D1_BRAND_1", "D1_BRAND_2", "D1_BRAND_3", "D1_BRAND_4",
                                                   "D1_BRAND_5", "D1_BRAND_6", "D1_BRAND_7", "D1_BRAND_8"};

static core_str_t table_get(void *context, core_str_t key) {
    const old_table *table = context;
    for (size_t index = 0; index < table->count; index++) {
        if (core_str_eq(key, core_str_from_cstr(table->pairs[index].key))) return table->pairs[index].value;
    }
    return (core_str_t){NULL, 0};
}

static void copy_map(const icash_map_t *map, venue_old_tills *tills) {
    memcpy(tills->ids[0], map->door, sizeof map->door);
    memcpy(tills->ids[1], map->bar, sizeof map->bar);
    memcpy(tills->ids[2], map->cash, sizeof map->cash);
    memcpy(tills->ids[3], map->card, sizeof map->card);
    tills->counts[0] = map->n_door;
    tills->counts[1] = map->n_bar;
    tills->counts[2] = map->n_cash;
    tills->counts[3] = map->n_card;
    memcpy(tills->tip, map->tip, sizeof map->tip);
    memcpy(tills->tip_bytes, map->tip_len, sizeof map->tip_len);
    tills->tip_count = map->n_tip;
}

bool venue_old_tills_load(const core_str_t values[5], venue_old_tills *tills) {
    static icash_map_t map;
    old_pair pairs[5];
    old_table table = {pairs, 5};
    club_config_t config = {.ctx = &table, .get = table_get};
    for (size_t index = 0; index < 5; index++) pairs[index] = (old_pair){icash_keys[index], values[index]};
    memset(tills, 0, sizeof *tills);
    if (!icash_map_load(&config, &map)) return false;
    copy_map(&map, tills);
    return true;
}

bool venue_old_terminals(core_str_t text, uint32_t terminals[OLD_TERMINALS], uint8_t *count) {
    return viva_terminals_parse(text, terminals, count);
}

bool venue_old_day(core_str_t from, int32_t *day) {
    old_pair pairs[1] = {{"VIVA_SALES_FROM", from}};
    old_table table = {pairs, 1};
    club_config_t config = {.ctx = &table, .get = table_get};
    return viva_start_day(&config, NOW_UTC, day);
}

static void put_required(old_pair *pairs) {
    pairs[0] = (old_pair){"D1_ACCOUNT", core_str_from_cstr("0123456789abcdef0123456789abcdef")};
    pairs[1] = (old_pair){"D1_DATABASE", core_str_from_cstr("00000000-0000-4000-8000-000000000001")};
    pairs[2] = (old_pair){"D1_TOKEN", core_str_from_cstr("example-token")};
    pairs[3] = (old_pair){"D1_MANAGE_KEY",
                          core_str_from_cstr("00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff")};
}

static uint8_t text_bytes(const char *text, uint8_t most) {
    uint8_t used = 0;
    while (used < most && text[used] != '\0') used++;
    return used;
}

static void copy_brand(const d1_brand_t *old, venue_old_brand *row) {
    memset(row, 0, sizeof *row);
    memcpy(row->outside, old->outside, sizeof row->outside);
    row->brand = old->brand.brand;
    row->name_bytes = text_bytes(old->brand.name, OLD_NAME);
    row->url_bytes = text_bytes(old->brand.url_base, OLD_URL);
    memcpy(row->name, old->brand.name, row->name_bytes);
    memcpy(row->url, old->brand.url_base, row->url_bytes);
}

bool venue_old_brands_load(const core_str_t values[OLD_BRANDS], venue_old_brands *brands) {
    static d1_config_t read;
    static d1wire_session_t session;
    old_pair pairs[4 + OLD_BRANDS];
    old_table table = {pairs, 4 + OLD_BRANDS};
    club_config_t config = {.ctx = &table, .get = table_get};
    put_required(pairs);
    for (size_t slot = 0; slot < OLD_BRANDS; slot++) pairs[4 + slot] = (old_pair){brand_keys[slot], values[slot]};
    memset(brands, 0, sizeof *brands);
    if (!d1_config_read(&config, &read)) return false;
    d1_session_load(&session, &read);
    for (uint8_t index = 0; index < session.n_brands && index < OLD_BRANDS; index++) {
        copy_brand(&session.brand[index], &brands->rows[index]);
    }
    brands->count = session.n_brands;
    return true;
}
