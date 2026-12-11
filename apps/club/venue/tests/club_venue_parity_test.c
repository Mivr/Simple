#include <string.h>

#include "apps/club/venue/tests/venue_parity.h"
#include "ctest/ctest.h"

static core_str_t text_of(const char *text) { return text == NULL ? (core_str_t){NULL, 0} : core_str_from_cstr(text); }

static venue_parity_verdict tills(const char *const texts[CLUB_VENUE_ICASH_KEYS]) {
    core_str_t values[CLUB_VENUE_ICASH_KEYS];
    for (size_t key = 0; key < CLUB_VENUE_ICASH_KEYS; key++) values[key] = text_of(texts[key]);
    return venue_parity_tills(values);
}

static venue_parity_verdict brands(const char *first, const char *second, uint8_t second_slot) {
    core_str_t values[CLUB_VENUE_BRAND_KEYS];
    memset(values, 0, sizeof values);
    values[0] = text_of(first);
    if (second_slot < CLUB_VENUE_BRAND_KEYS) values[second_slot] = text_of(second);
    return venue_parity_brands(values);
}

static void t_the_icash_map_agrees_with_the_old_loader(ctest_t *test) {
    CHECK_EQ_U64(test, tills((const char *const[]){"1,5", "4", "1", "3,7", "TIP-1,9001"}), PARITY_SAME_VALUE);
    CHECK_EQ_U64(test, tills((const char *const[]){"1,2,3,4,5,6,7,8", "4294967295", "9", "10", "!,~,a,12345678901234567890"}), PARITY_SAME_VALUE);
    CHECK_EQ_U64(test, tills((const char *const[]){NULL, NULL, NULL, NULL, NULL}), PARITY_SAME_UNCONFIGURED);
    CHECK_EQ_U64(test, tills((const char *const[]){"", "", "", "", ""}), PARITY_SAME_UNCONFIGURED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", NULL, "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "", "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"01", "4", "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "4294967296", "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1,2,3,4,5,6,7,8,9", "10", "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1,1", "4", "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1,4", "4", "1", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "4", "1,3", "3", "T"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "4", "1", "3", "A,B,C,D,E"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "4", "1", "3", "123456789012345678901"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "4", "1", "3", "T,"}), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, tills((const char *const[]){"1", "4", "1", "3", "T\x7f"}), PARITY_SAME_REFUSED);
}

static void t_the_viva_config_agrees_with_the_old_loader(ctest_t *test) {
    CHECK_EQ_U64(test, venue_parity_viva(text_of("16000001,16000002"), text_of("2025-01-01")), PARITY_SAME_VALUE);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16"), text_of(NULL)),
                  PARITY_SAME_VALUE);
    CHECK_EQ_U64(test, venue_parity_viva(text_of(NULL), text_of(NULL)), PARITY_SAME_UNCONFIGURED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of(""), text_of("")), PARITY_SAME_UNCONFIGURED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17"), text_of(NULL)),
                  PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("7,7"), text_of(NULL)), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("07"), text_of(NULL)), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("1,"), text_of(NULL)), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("4294967296"), text_of(NULL)), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, venue_parity_viva(text_of("1"), text_of("2025-02-30")), PARITY_SAME_REFUSED);
}

static void t_the_d1_brands_agree_with_the_old_loader(ctest_t *test) {
    static const char good[] = "5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club";
    static const char other[] = "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Кафе Пример";
    CHECK_EQ_U64(test, brands(good, other, 4), PARITY_SAME_VALUE);
    CHECK_EQ_U64(test, brands(NULL, other, 7), PARITY_SAME_VALUE);
    CHECK_EQ_U64(test, brands(NULL, NULL, 8), PARITY_SAME_UNCONFIGURED);
    CHECK_EQ_U64(test, brands(good, good, 1), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, brands(good, "6D2E3F4A-5B6C-4D7E-9F80-A1B2C3D4E5F6 u n", 2), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, brands(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6  n", 2), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, brands(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u", 2), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, brands(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u 12345678901234567890123456789", 2),
                  PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, brands(good, "6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u a\xc3", 2), PARITY_SAME_REFUSED);
    CHECK_EQ_U64(test, brands("6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 u  spaced name ", NULL, 8), PARITY_SAME_VALUE);
}

CTEST_SUITE("club_venue_parity",
            {"the_icash_map_agrees_with_the_old_loader", t_the_icash_map_agrees_with_the_old_loader},
            {"the_viva_config_agrees_with_the_old_loader", t_the_viva_config_agrees_with_the_old_loader},
            {"the_d1_brands_agree_with_the_old_loader", t_the_d1_brands_agree_with_the_old_loader})
