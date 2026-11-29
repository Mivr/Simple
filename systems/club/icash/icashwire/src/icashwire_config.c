#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashwire/src/icashwire_internal.h"

static const char key_api[] = "ICASH_KEY";
static const char key_secret[] = "ICASH_SECRET";
static const char key_user[] = "ICASH_USER";
static const char key_warehouse[] = "ICASH_WAREHOUSE";
static const char key_door[] = "ICASH_DOOR_REGISTERS";
static const char key_bar[] = "ICASH_BAR_REGISTERS";
static const char key_cash[] = "ICASH_CASH_PAY_TYPES";
static const char key_card[] = "ICASH_CARD_PAY_TYPES";
static const char key_tips[] = "ICASH_TIP_ITEMS";
static const char key_from[] = "ICASH_RECEIPTS_FROM";

static core_str_t value_of(const club_config_t *config, const char *key) {
    core_str_t none = {NULL, 0};
    if (config->get == NULL) return none;
    return config->get(config->ctx, core_str_from_cstr(key));
}

static bool printable(core_str_t text, size_t max, bool comma_ok) {
    size_t index;
    if (text.ptr == NULL || text.len == 0 || text.len > max) return false;
    for (index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < 0x21 || byte > 0x7E || (!comma_ok && byte == ',')) return false;
    }
    return true;
}

static bool held(const uint32_t *ids, uint8_t count, uint32_t value) {
    uint8_t index;
    for (index = 0; index < count; index++) {
        if (ids[index] == value) return true;
    }
    return false;
}

static bool id_list(core_str_t text, uint32_t ids[ICASH_MAP_IDS], uint8_t *count) {
    core_str_t rest = text, part;
    uint32_t value;
    *count = 0;
    if (text.ptr == NULL || text.len == 0) return false;
    while (icash_next_part(&rest, &part)) {
        if (*count == ICASH_MAP_IDS || !icash_strict_id(part, &value) || held(ids, *count, value)) return false;
        ids[(*count)++] = value;
    }
    return true;
}

static bool apart(const uint32_t *left, uint8_t n_left, const uint32_t *right, uint8_t n_right) {
    uint8_t index;
    for (index = 0; index < n_right; index++) {
        if (held(left, n_left, right[index])) return false;
    }
    return true;
}

static bool tip_list(core_str_t text, icash_map_t *map) {
    core_str_t rest = text, part;
    map->n_tip = 0;
    if (text.ptr == NULL || text.len == 0) return false;
    while (icash_next_part(&rest, &part)) {
        if (map->n_tip == ICASH_TIP_ITEMS || !printable(part, ICASH_TIP_BYTES, false)) return false;
        memcpy(map->tip[map->n_tip], part.ptr, part.len);
        map->tip_len[map->n_tip++] = (uint8_t)part.len;
    }
    return true;
}

bool icash_map_load(const club_config_t *config, icash_map_t *out) {
    icash_map_t map;
    if (config == NULL || out == NULL) return false;
    memset(&map, 0, sizeof map);
    if (!id_list(value_of(config, key_door), map.door, &map.n_door)) return false;
    if (!id_list(value_of(config, key_bar), map.bar, &map.n_bar)) return false;
    if (!id_list(value_of(config, key_cash), map.cash, &map.n_cash)) return false;
    if (!id_list(value_of(config, key_card), map.card, &map.n_card)) return false;
    if (!apart(map.door, map.n_door, map.bar, map.n_bar) || !apart(map.cash, map.n_cash, map.card, map.n_card)) {
        return false;
    }
    if (!tip_list(value_of(config, key_tips), &map)) return false;
    *out = map;
    return true;
}

bool icash_map_valid(const club_config_t *config) {
    icash_map_t map;
    return icash_map_load(config, &map);
}

static bool from_day(core_str_t text, int32_t *day) {
    if (text.ptr == NULL || text.len == 0) {
        *day = ICASH_FROM_DAY_NONE;
        return true;
    }
    return eutime_day_from_text(text, day);
}

bool icash_creds_load(const club_config_t *config, icash_creds_t *out) {
    icash_creds_t creds;
    uint32_t value;
    creds.key = value_of(config, key_api);
    creds.secret = value_of(config, key_secret);
    creds.user = value_of(config, key_user);
    creds.warehouse = value_of(config, key_warehouse);
    if (!printable(creds.key, ICASH_KEY_MAX_BYTES, true)) return false;
    if (creds.secret.ptr == NULL || creds.secret.len == 0 || creds.secret.len > ICASH_SECRET_MAX_BYTES) return false;
    if (!icash_strict_id(creds.user, &value) || !icash_strict_id(creds.warehouse, &value)) return false;
    if (!from_day(value_of(config, key_from), &creds.from_day)) return false;
    *out = creds;
    return true;
}
