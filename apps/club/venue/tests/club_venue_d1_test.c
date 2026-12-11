#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"

static core_str_t values[CLUB_VENUE_BRAND_KEYS];
static club_venue_brands brands;

static const char good[] = "5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://club.example/events Example Club";
static const uint8_t good_id[16] = {0x5c, 0x1d, 0x2e, 0x3f, 0x4a, 0x5b, 0x4c, 0x6d,
                                    0x8e, 0x7f, 0x90, 0xa1, 0xb2, 0xc3, 0xd4, 0xe5};

static void clear(void) {
    for (size_t slot = 0; slot < CLUB_VENUE_BRAND_KEYS; slot++) values[slot] = (core_str_t){NULL, 0};
}

static bool refused_as(const char *value, uint8_t rule) {
    static club_venue_brands zero;
    club_venue_refusal refusal;
    clear();
    values[2] = core_str_from_cstr(value);
    refusal = club_venue_brands_parse(values, &brands);
    return refusal.rule == rule && refusal.key == VENUE_KEY_BRAND_FIRST + 2 && memcmp(&brands, &zero, sizeof zero) == 0;
}

static bool accepted(const char *value) {
    clear();
    values[0] = core_str_from_cstr(value);
    return club_venue_brands_parse(values, &brands).rule == VENUE_OK && brands.fixed.count == 1;
}

static void t_a_brand_becomes_a_row_of_its_slot(ctest_t *test) {
    clear();
    values[1] = core_str_from_cstr(good);
    values[4] = core_str_from_cstr("6d2e3f4a-5b6c-4d7e-9f80-a1b2c3d4e5f6 https://cafe.example/program Кафе Пример");
    CHECK_EQ_U64(test, club_venue_brands_parse(values, &brands).rule, VENUE_OK);
    CHECK_EQ_U64(test, brands.fixed.count, 2);
    CHECK(test, memcmp(brands.rows[0].outside, good_id, sizeof good_id) == 0);
    CHECK_EQ_U64(test, brands.rows[0].brand, 2);
    CHECK_EQ_U64(test, brands.rows[0].url_bytes, 27);
    CHECK_EQ_U64(test, brands.rows[0].name_bytes, 12);
    CHECK(test, memcmp(brands.rows[0].url, "https://club.example/events", 27) == 0);
    CHECK(test, memcmp(brands.rows[0].name, "Example Club", 12) == 0);
    CHECK_EQ_U64(test, brands.rows[1].brand, 5);
    CHECK_EQ_U64(test, brands.rows[1].name_bytes, 21);
    CHECK_EQ_U64(test, brands.rows[2].brand, 0);
}

static void t_no_brand_key_is_no_brand(ctest_t *test) {
    static club_venue_brands zero;
    clear();
    CHECK_EQ_U64(test, club_venue_brands_parse(values, &brands).rule, VENUE_OK);
    CHECK(test, memcmp(&brands, &zero, sizeof zero) == 0);
    values[7] = core_str_from_cstr("");
    CHECK_EQ_U64(test, club_venue_brands_parse(values, &brands).rule, VENUE_OK);
    CHECK_EQ_U64(test, brands.fixed.count, 0);
}

static void t_eight_brands_fill_every_row(ctest_t *test) {
    static char texts[CLUB_VENUE_BRAND_KEYS][96];
    clear();
    for (size_t slot = 0; slot < CLUB_VENUE_BRAND_KEYS; slot++) {
        memcpy(texts[slot], good, sizeof good);
        texts[slot][35] = (char)('0' + slot);
        values[slot] = core_str_from_cstr(texts[slot]);
    }
    CHECK_EQ_U64(test, club_venue_brands_parse(values, &brands).rule, VENUE_OK);
    CHECK_EQ_U64(test, brands.fixed.count, 8);
    CHECK_EQ_U64(test, brands.rows[7].brand, 8);
    CHECK_EQ_U64(test, brands.rows[7].outside[15], 0xe7);
}

static void t_the_edges_of_address_and_name_are_accepted(ctest_t *test) {
    CHECK(test, accepted("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 a b"));
    CHECK(test, accepted("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 ~!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!!! b"));
    CHECK_EQ_U64(test, brands.rows[0].url_bytes, 40);
    CHECK(test, accepted("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u 1234567890123456789012345678"));
    CHECK_EQ_U64(test, brands.rows[0].name_bytes, 28);
    CHECK(test, accepted("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u  lead and trail "));
    CHECK(test, accepted("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u \x20\x7e\xc3\xa9"));
}

static void t_a_brand_of_the_wrong_shape_is_refused(ctest_t *test) {
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 ", VENUE_NOT_A_BRAND));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5_u n", VENUE_NOT_A_BRAND));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 url", VENUE_NOT_A_BRAND));
    CHECK(test, refused_as("short", VENUE_NOT_A_BRAND));
    CHECK(test, refused_as("5C1D2E3F-4A5B-4C6D-8E7F-90A1B2C3D4E5 ", VENUE_NOT_A_BRAND));
}

static void t_an_outside_id_that_is_not_a_lowercase_uuid_is_refused(ctest_t *test) {
    CHECK(test, refused_as("5C1D2E3F-4A5B-4C6D-8E7F-90A1B2C3D4E5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4eF u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f4-a5b-4c6d-8e7f-90a1b2c3d4e5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e- u n", VENUE_NOT_AN_OUTSIDE_ID));
}

static void t_an_outside_id_with_a_misplaced_dash_or_digit_is_refused(ctest_t *test) {
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4g5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4`5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4/5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4:5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3fa4a5b-4c6d-8e7f-90a1b2c3d4e5 u n", VENUE_NOT_AN_OUTSIDE_ID));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5a u n", VENUE_NOT_A_BRAND));
}

static void t_an_address_outside_the_rules_is_refused(ctest_t *test) {
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5  n", VENUE_NOT_AN_ADDRESS));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 12345678901234567890123456789012345678901 n",
                           VENUE_NOT_AN_ADDRESS));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u\x7f n", VENUE_NOT_AN_ADDRESS));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u\x1f n", VENUE_NOT_AN_ADDRESS));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 \xc3\xa9 n", VENUE_NOT_AN_ADDRESS));
}

static void t_a_name_outside_the_rules_is_refused(ctest_t *test) {
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u 12345678901234567890123456789", VENUE_NOT_A_NAME));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u ", VENUE_NOT_A_NAME));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u a\x1f", VENUE_NOT_A_NAME));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u a\tb", VENUE_NOT_A_NAME));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u a\x7f", VENUE_NOT_A_NAME));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u a\xc3", VENUE_NOT_A_NAME));
    CHECK(test, refused_as("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 u \xed\xa0\x80", VENUE_NOT_A_NAME));
}

static void t_a_repeated_outside_id_is_refused_at_its_second_slot(ctest_t *test) {
    club_venue_refusal refusal;
    clear();
    values[1] = core_str_from_cstr(good);
    values[6] = core_str_from_cstr("5c1d2e3f-4a5b-4c6d-8e7f-90a1b2c3d4e5 https://other.example/ Other");
    refusal = club_venue_brands_parse(values, &brands);
    CHECK_EQ_U64(test, refusal.rule, VENUE_SAME_BRAND);
    CHECK_EQ_U64(test, refusal.key, VENUE_KEY_BRAND_FIRST + 6);
    CHECK_EQ_U64(test, brands.fixed.count, 0);
}

CTEST_SUITE("club_venue_d1",
            {"a_brand_becomes_a_row_of_its_slot", t_a_brand_becomes_a_row_of_its_slot},
            {"no_brand_key_is_no_brand", t_no_brand_key_is_no_brand},
            {"eight_brands_fill_every_row", t_eight_brands_fill_every_row},
            {"the_edges_of_address_and_name_are_accepted", t_the_edges_of_address_and_name_are_accepted},
            {"a_brand_of_the_wrong_shape_is_refused", t_a_brand_of_the_wrong_shape_is_refused},
            {"an_outside_id_that_is_not_a_lowercase_uuid_is_refused",
             t_an_outside_id_that_is_not_a_lowercase_uuid_is_refused},
            {"an_outside_id_with_a_misplaced_dash_or_digit_is_refused", t_an_outside_id_with_a_misplaced_dash_or_digit_is_refused},
            {"an_address_outside_the_rules_is_refused", t_an_address_outside_the_rules_is_refused},
            {"a_name_outside_the_rules_is_refused", t_a_name_outside_the_rules_is_refused},
            {"a_repeated_outside_id_is_refused_at_its_second_slot",
             t_a_repeated_outside_id_is_refused_at_its_second_slot})
