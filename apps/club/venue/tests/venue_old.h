#ifndef APPS_CLUB_VENUE_TESTS_VENUE_OLD_H
#define APPS_CLUB_VENUE_TESTS_VENUE_OLD_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { OLD_LISTS = 4, OLD_IDS = 8, OLD_TIPS = 4, OLD_TIP_BYTES = 20, OLD_TERMINALS = 16, OLD_BRANDS = 8, OLD_NAME = 28, OLD_URL = 40 };

typedef struct venue_old_tills {
    uint32_t ids[OLD_LISTS][OLD_IDS];
    uint8_t counts[OLD_LISTS];
    char tip[OLD_TIPS][OLD_TIP_BYTES];
    uint8_t tip_bytes[OLD_TIPS];
    uint8_t tip_count;
} venue_old_tills;

typedef struct venue_old_brand {
    uint8_t outside[16];
    uint8_t brand;
    uint8_t name_bytes;
    uint8_t url_bytes;
    char name[OLD_NAME];
    char url[OLD_URL];
} venue_old_brand;

typedef struct venue_old_brands {
    venue_old_brand rows[OLD_BRANDS];
    uint8_t count;
} venue_old_brands;

bool venue_old_tills_load(const core_str_t values[5], venue_old_tills *tills);
bool venue_old_terminals(core_str_t text, uint32_t terminals[OLD_TERMINALS], uint8_t *count);
bool venue_old_day(core_str_t from, int32_t *day);
bool venue_old_brands_load(const core_str_t values[OLD_BRANDS], venue_old_brands *brands);

#endif
