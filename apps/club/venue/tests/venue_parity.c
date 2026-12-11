#include <string.h>

#include "apps/club/venue/tests/venue_old.h"
#include "apps/club/venue/tests/venue_parity.h"

static icash_tills_set new_tills;
static icash_tills_set zero_tills;
static venue_old_tills old_tills;
static viva_config_set new_config;
static uint32_t old_terminals[OLD_TERMINALS];
static club_venue_brands new_brands;
static venue_old_brands old_brands;

static bool any_present(const core_str_t *values, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (club_venue_present(values[index])) return true;
    }
    return false;
}

static bool tills_equal(void) {
    const uint32_t *lists[OLD_LISTS] = {new_tills.door, new_tills.bar, new_tills.cash, new_tills.card};
    const uint8_t counts[OLD_LISTS] = {new_tills.door_count, new_tills.bar_count, new_tills.cash_count, new_tills.card_count};
    for (size_t list = 0; list < OLD_LISTS; list++) {
        if (counts[list] != old_tills.counts[list]) return false;
        if (memcmp(lists[list], old_tills.ids[list], sizeof old_tills.ids[list]) != 0) return false;
    }
    if (new_tills.tip_count != old_tills.tip_count) return false;
    if (memcmp(new_tills.tip_bytes, old_tills.tip_bytes, sizeof old_tills.tip_bytes) != 0) return false;
    return memcmp(new_tills.tip, old_tills.tip, sizeof old_tills.tip) == 0;
}

venue_parity_verdict venue_parity_tills(const core_str_t values[CLUB_VENUE_ICASH_KEYS]) {
    club_venue_refusal refusal = club_venue_tills(values, &new_tills);
    bool old_ok = venue_old_tills_load(values, &old_tills);
    if (!any_present(values, CLUB_VENUE_ICASH_KEYS)) {
        bool unconfigured = refusal.rule == VENUE_OK && memcmp(&new_tills, &zero_tills, sizeof zero_tills) == 0;
        return unconfigured && !old_ok ? PARITY_SAME_UNCONFIGURED : PARITY_DIFFERENT;
    }
    if (old_ok != (refusal.rule == VENUE_OK)) return PARITY_DIFFERENT;
    if (!old_ok) return memcmp(&new_tills, &zero_tills, sizeof zero_tills) == 0 ? PARITY_SAME_REFUSED : PARITY_DIFFERENT;
    return tills_equal() ? PARITY_SAME_VALUE : PARITY_DIFFERENT;
}

static bool old_viva(core_str_t terminals, core_str_t from, uint8_t *count, int32_t *day) {
    *count = 0;
    *day = 0;
    memset(old_terminals, 0, sizeof old_terminals);
    if (club_venue_present(terminals) && !venue_old_terminals(terminals, old_terminals, count)) return false;
    return !club_venue_present(from) || venue_old_day(from, day);
}

static bool viva_equal(uint8_t count, int32_t day, bool dated) {
    if (new_config.terminal_count != count || memcmp(new_config.terminals, old_terminals, sizeof old_terminals) != 0) return false;
    return new_config.start_set == (dated ? 1u : 0u) && new_config.start_day == day;
}

venue_parity_verdict venue_parity_viva(core_str_t terminals, core_str_t from) {
    club_venue_refusal refusal = club_venue_viva(terminals, from, &new_config);
    uint8_t count = 0;
    int32_t day = 0;
    bool old_ok = old_viva(terminals, from, &count, &day);
    if (old_ok != (refusal.rule == VENUE_OK)) return PARITY_DIFFERENT;
    if (!old_ok) return new_config.terminal_count == 0 && new_config.start_set == 0 ? PARITY_SAME_REFUSED : PARITY_DIFFERENT;
    if (!viva_equal(count, day, club_venue_present(from))) return PARITY_DIFFERENT;
    return count == 0 && !club_venue_present(from) ? PARITY_SAME_UNCONFIGURED : PARITY_SAME_VALUE;
}

static bool row_equal(const d1_brand_row *row, const venue_old_brand *old) {
    if (memcmp(row->outside, old->outside, sizeof old->outside) != 0 || row->brand != old->brand) return false;
    if (row->name_bytes != old->name_bytes || row->url_bytes != old->url_bytes) return false;
    if (memcmp(row->name, old->name, sizeof old->name) != 0) return false;
    return memcmp(row->url, old->url, sizeof old->url) == 0;
}

venue_parity_verdict venue_parity_brands(const core_str_t values[CLUB_VENUE_BRAND_KEYS]) {
    club_venue_refusal refusal = club_venue_brands_parse(values, &new_brands);
    bool old_ok = venue_old_brands_load(values, &old_brands);
    if (old_ok != (refusal.rule == VENUE_OK)) return PARITY_DIFFERENT;
    if (!old_ok) return new_brands.fixed.count == 0 ? PARITY_SAME_REFUSED : PARITY_DIFFERENT;
    if (new_brands.fixed.count != old_brands.count) return PARITY_DIFFERENT;
    for (uint8_t index = 0; index < old_brands.count && index < OLD_BRANDS; index++) {
        if (!row_equal(&new_brands.rows[index], &old_brands.rows[index])) return PARITY_DIFFERENT;
    }
    return old_brands.count == 0 ? PARITY_SAME_UNCONFIGURED : PARITY_SAME_VALUE;
}
