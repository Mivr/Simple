#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/venue/src/club_venue_part.h"

enum { ID_LISTS = 4 };

static club_venue_refusal refusal_of(club_venue_rule rule, club_venue_key key) { return (club_venue_refusal){.rule = rule, .key = key}; }

static club_venue_refusal id_lists(const core_str_t values[CLUB_VENUE_ICASH_KEYS], icash_tills_set *tills) {
    uint32_t *lists[ID_LISTS] = {tills->door, tills->bar, tills->cash, tills->card};
    uint8_t *counts[ID_LISTS] = {&tills->door_count, &tills->bar_count, &tills->cash_count, &tills->card_count};
    for (club_venue_key key = VENUE_KEY_DOOR; key < ID_LISTS; key++) {
        club_venue_rule rule = club_venue_ids(values[key], lists[key], ICASH_TILLS_IDS, counts[key]);
        if (rule != VENUE_OK) return refusal_of(rule, key);
    }
    return refusal_of(VENUE_OK, VENUE_KEY_DOOR);
}

static bool apart(const uint32_t *left, uint8_t left_count, const uint32_t *right, uint8_t right_count) {
    for (uint8_t index = 0; index < right_count && index < ICASH_TILLS_IDS; index++) {
        for (uint8_t other = 0; other < left_count && other < ICASH_TILLS_IDS; other++) {
            if (left[other] == right[index]) return false;
        }
    }
    return true;
}

static club_venue_refusal missing_key(const core_str_t values[CLUB_VENUE_ICASH_KEYS], bool *none) {
    uint8_t given = 0;
    for (uint8_t key = 0; key < CLUB_VENUE_ICASH_KEYS; key++) {
        if (club_venue_present(values[key])) given++;
    }
    *none = given == 0;
    for (club_venue_key key = VENUE_KEY_DOOR; key < CLUB_VENUE_ICASH_KEYS && given > 0; key++) {
        if (!club_venue_present(values[key])) return refusal_of(VENUE_PARTIAL, key);
    }
    return refusal_of(VENUE_OK, VENUE_KEY_DOOR);
}

static club_venue_refusal checked(const core_str_t values[CLUB_VENUE_ICASH_KEYS], icash_tills_set *tills) {
    club_venue_refusal refusal = id_lists(values, tills);
    club_venue_rule rule;
    if (refusal.rule != VENUE_OK) return refusal;
    if (!apart(tills->door, tills->door_count, tills->bar, tills->bar_count)) return refusal_of(VENUE_SHARES_DOOR, VENUE_KEY_BAR);
    if (!apart(tills->cash, tills->cash_count, tills->card, tills->card_count)) {
        return refusal_of(VENUE_SHARES_CASH, VENUE_KEY_CARD);
    }
    rule = club_venue_tip_parts(values[VENUE_KEY_TIPS], tills);
    return refusal_of(rule, VENUE_KEY_TIPS);
}

club_venue_refusal club_venue_tills(const core_str_t values[CLUB_VENUE_ICASH_KEYS], icash_tills_set *tills) {
    bool none = false;
    club_venue_refusal refusal = missing_key(values, &none);
    memset(tills, 0, sizeof *tills);
    if (refusal.rule != VENUE_OK || none) return refusal;
    refusal = checked(values, tills);
    if (refusal.rule != VENUE_OK) memset(tills, 0, sizeof *tills);
    return refusal;
}
