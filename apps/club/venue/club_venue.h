#ifndef APPS_CLUB_VENUE_CLUB_VENUE_H
#define APPS_CLUB_VENUE_CLUB_VENUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/rootsetup/rootsetting.h"
#include "systems/outside/d1/catalog/d1_catalog.h"
#include "systems/outside/icash/catalog/icash_catalog.h"
#include "systems/outside/viva/catalog/viva_catalog.h"

enum { CLUB_SETTINGS = 5, CLUB_VENUE_ICASH_KEYS = 5, CLUB_VENUE_BRAND_KEYS = 8, CLUB_HOLD_SLOTS = 1 };

typedef enum {
    VENUE_KEY_DOOR = 0,
    VENUE_KEY_BAR,
    VENUE_KEY_CASH,
    VENUE_KEY_CARD,
    VENUE_KEY_TIPS,
    VENUE_KEY_TERMINALS,
    VENUE_KEY_SALES_FROM,
    VENUE_KEY_BRAND_FIRST,
    VENUE_KEYS = VENUE_KEY_BRAND_FIRST + CLUB_VENUE_BRAND_KEYS
} club_venue_key;

typedef enum {
    VENUE_OK = 0,
    VENUE_NOT_IDS,
    VENUE_TOO_MANY,
    VENUE_REPEATED,
    VENUE_SHARES_DOOR,
    VENUE_SHARES_CASH,
    VENUE_NOT_TIPS,
    VENUE_PARTIAL,
    VENUE_NOT_A_DAY,
    VENUE_NOT_A_BRAND,
    VENUE_NOT_AN_OUTSIDE_ID,
    VENUE_NOT_AN_ADDRESS,
    VENUE_NOT_A_NAME,
    VENUE_SAME_BRAND,
    VENUE_RULES
} club_venue_rule;

typedef struct club_venue_refusal {
    club_venue_rule rule;
    club_venue_key key;
} club_venue_refusal;

typedef struct club_venue_brands {
    d1_brands_set fixed;
    d1_brand_row rows[CLUB_VENUE_BRAND_KEYS];
} club_venue_brands;

_Static_assert(offsetof(club_venue_brands, rows) == sizeof(d1_brands_set), "the rows follow the fixed part as in the event");

extern const root_setting club_settings[CLUB_SETTINGS];

const char *club_venue_key_name(uint32_t key);
const char *club_venue_rule_text(uint32_t rule);
bool club_venue_present(core_str_t value);
club_venue_rule club_venue_ids(core_str_t text, uint32_t *ids, uint8_t most, uint8_t *count);
club_venue_refusal club_venue_tills(const core_str_t values[CLUB_VENUE_ICASH_KEYS], icash_tills_set *tills);
club_venue_refusal club_venue_viva(core_str_t terminals, core_str_t from, viva_config_set *config);
club_venue_refusal club_venue_brands_parse(const core_str_t values[CLUB_VENUE_BRAND_KEYS], club_venue_brands *brands);

#endif
