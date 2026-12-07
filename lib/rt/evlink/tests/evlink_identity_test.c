#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum {
    BODY_CAP = 1024,
    PAIR_BODY = 376,
    ALPHA_AT = 16,
    ALPHA_POSITION_AT = 64,
    ALPHA_CATALOGS_AT = 72,
    ALPHA_OUTLETS_AT = 74,
    ALPHA_ZERO_AT = 76,
    ALPHA_FIRST_CATALOG_AT = 80,
    ALPHA_SECOND_CATALOG_AT = 120,
    ALPHA_OUTLET_PAD_AT = 162,
    ROUTE_AT = 360,
    ROUTE_SINCE_AT = 368,
    LATE_GROUP = 4096
};

static kit_host g_host;
static evlink g_fresh;
static _Alignas(8) unsigned char g_windows[2 * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_body[BODY_CAP];
static unsigned char g_damaged[BODY_CAP];

static void store16(unsigned char *bytes, uint16_t value) {
    bytes[0] = (unsigned char)(value & 0xFFu);
    bytes[1] = (unsigned char)(value >> 8);
}

static void store64(unsigned char *bytes, uint64_t value) {
    uint32_t index;
    for (index = 0; index < 8; index++) bytes[index] = (unsigned char)((value >> (8 * index)) & 0xFFu);
}

static evlink_rc reopen_pair_file_with(const ev_application *application) {
    if (!link_kit_start() || evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)) != EVLINK_OK) return EVLINK_ARG;
    return evlink_kit_open(&g_host, kit_plan(1, application));
}

static uint32_t pair_body(ctest_t *test) {
    const evplan *plan;
    evlink_args args;
    uint32_t bytes;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    bytes = evlink_body(&g_host.links, g_body, BODY_CAP);
    args = (evlink_args){plan, &g_host.file, g_windows, KIT_WINDOW_BYTES, false};
    CHECK(test, evlink_init(&g_fresh, &args));
    memcpy(g_damaged, g_body, bytes);
    return bytes;
}

static evlink_rc apply_damaged(uint32_t bytes, uint64_t group) {
    rawfile_record record;
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_OPEN;
    record.size = (uint32_t)(16u + ((bytes + 7u) & ~7u));
    record.offset = group;
    record.group = group;
    record.body = g_damaged;
    record.body_bytes = bytes;
    return evlink_apply(&g_fresh, &record);
}

static void t_file_with_more_systems_than_build_is_systems(ctest_t *test) {
    CHECK_EQ_U64(test, reopen_pair_file_with(&solo_application), EVLINK_SYSTEMS);
}

static void t_file_with_another_system_name_is_systems(ctest_t *test) {
    CHECK_EQ_U64(test, reopen_pair_file_with(&evlink_pair_renamed_application), EVLINK_SYSTEMS);
}

static void t_catalog_grown_by_new_build_opens(ctest_t *test) {
    CHECK_EQ_U64(test, reopen_pair_file_with(&pair_grown_application), EVLINK_OK);
}

static void t_catalog_forked_by_new_build_is_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, reopen_pair_file_with(&evlink_pair_forked_application), EVLINK_CATALOG);
}

static void t_catalog_removed_by_new_build_is_catalog(ctest_t *test) {
    CHECK_EQ_U64(test, reopen_pair_file_with(&pair_bare_application), EVLINK_CATALOG);
}

static void t_catalog_longer_in_file_than_build_is_catalog(ctest_t *test) {
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &pair_grown_application)), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(1, &evlink_pair_application)), EVLINK_CATALOG);
}

static void t_system_added_by_new_build_opens(ctest_t *test) {
    CHECK_EQ_U64(test, reopen_pair_file_with(&trio_application), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 2);
}

static void t_open_listing_fewer_systems_than_earlier_open_is_systems(ctest_t *test) {
    const evplan *solo;
    evlink_args args;
    uint32_t bytes;
    CHECK(test, link_kit_start());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_OK);
    solo = kit_plan(1, &solo_application);
    args = (evlink_args){solo, &g_host.file, g_windows, KIT_WINDOW_BYTES, false};
    CHECK(test, evlink_init(&g_fresh, &args));
    g_fresh.starts = 1;
    CHECK_EQ_U64(test, evlink_begin(&g_fresh), EVLINK_OK);
    bytes = evlink_body(&g_fresh, g_body, BODY_CAP);
    CHECK_EQ_U64(test, bytes, 16 + 64 + 80 + 8 + 0);
    kit_group_begin(&g_host);
    CHECK(test, kit_group_body(&g_host, RAWFILE_OPEN, g_body, bytes));
    CHECK_EQ_U64(test, kit_group_commit(&g_host), RAWFILE_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, kit_plan(0, &evlink_pair_application)), EVLINK_SYSTEMS);
}

static void t_valid_body_applies_its_positions_routes_and_outlets(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    CHECK_EQ_U64(test, bytes, PAIR_BODY);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_fresh), 1);
    CHECK(test, g_fresh.targets[ALPHA].known && g_fresh.targets[BETA].known);
    CHECK_EQ_U64(test, g_fresh.targets[BETA].next, 64);
    CHECK(test, g_fresh.routes[0].known);
    CHECK_EQ_U64(test, g_fresh.routes[0].since, 64);
    CHECK_EQ_U64(test, g_fresh.latest[ALPHA].count, 1);
    CHECK_EQ_U64(test, g_fresh.latest[ALPHA].kinds[0], ALPHA_MARK);
    CHECK_EQ_U64(test, g_fresh.latest[BETA].kinds[0], BETA_NOTE);
}

static void t_short_or_long_body_is_corrupt(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    CHECK_EQ_U64(test, apply_damaged(bytes - 1, 64), EVLINK_CORRUPT);
    CHECK_EQ_U64(test, apply_damaged(bytes - 16, 64), EVLINK_CORRUPT);
    CHECK_EQ_U64(test, apply_damaged(0, 64), EVLINK_CORRUPT);
    memset(g_damaged + bytes, 0, 8);
    CHECK_EQ_U64(test, apply_damaged(bytes + 8, 64), EVLINK_CORRUPT);
    CHECK(test, !g_fresh.opened);
}

static void t_counts_above_caps_are_corrupt(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    store16(g_damaged, 17);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    memcpy(g_damaged, g_body, bytes);
    store16(g_damaged + 2, 257);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    memcpy(g_damaged, g_body, bytes);
    store16(g_damaged + ALPHA_CATALOGS_AT, 17);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    memcpy(g_damaged, g_body, bytes);
    store16(g_damaged + ALPHA_OUTLETS_AT, 257);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
}

static void t_zero_fields_that_are_not_zero_are_corrupt(ctest_t *test) {
    static const uint32_t places[] = {4, 7, ALPHA_ZERO_AT, ALPHA_ZERO_AT + 3, ALPHA_FIRST_CATALOG_AT + 2,
                                      ALPHA_OUTLET_PAD_AT, ALPHA_OUTLET_PAD_AT + 5};
    uint32_t bytes = pair_body(test);
    uint32_t index;
    for (index = 0; index < sizeof places / sizeof places[0]; index++) {
        memcpy(g_damaged, g_body, bytes);
        g_damaged[places[index]] = 1;
        CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    }
}

static void t_wrong_start_number_is_corrupt(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    store64(g_damaged + 8, 2);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    store64(g_damaged + 8, 0);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
}

static void t_position_outside_the_file_part_is_corrupt(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    store64(g_damaged + ALPHA_POSITION_AT, 72);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    store64(g_damaged + ALPHA_POSITION_AT, 56);
    CHECK_EQ_U64(test, apply_damaged(bytes, LATE_GROUP), EVLINK_CORRUPT);
    store64(g_damaged + ALPHA_POSITION_AT, 68);
    CHECK_EQ_U64(test, apply_damaged(bytes, LATE_GROUP), EVLINK_CORRUPT);
    store64(g_damaged + ALPHA_POSITION_AT, UINT64_MAX);
    CHECK_EQ_U64(test, apply_damaged(bytes, LATE_GROUP), EVLINK_CORRUPT);
    store64(g_damaged + ALPHA_POSITION_AT, LATE_GROUP);
    CHECK_EQ_U64(test, apply_damaged(bytes, LATE_GROUP), EVLINK_OK);
}

static void t_route_since_outside_the_file_part_is_corrupt(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    store64(g_damaged + ROUTE_SINCE_AT, LATE_GROUP + 8);
    CHECK_EQ_U64(test, apply_damaged(bytes, LATE_GROUP), EVLINK_CORRUPT);
    store64(g_damaged + ROUTE_SINCE_AT, 8);
    CHECK_EQ_U64(test, apply_damaged(bytes, LATE_GROUP), EVLINK_CORRUPT);
}

static void t_route_with_bad_system_numbers_is_corrupt(ctest_t *test) {
    static const uint16_t from_into[][2] = {{0, 2}, {1, 0}, {3, 2}, {1, 3}, {2, 2}};
    uint32_t bytes = pair_body(test);
    uint32_t index;
    for (index = 0; index < sizeof from_into / sizeof from_into[0]; index++) {
        memcpy(g_damaged, g_body, bytes);
        store16(g_damaged + ROUTE_AT, from_into[index][0]);
        store16(g_damaged + ROUTE_AT + 4, from_into[index][1]);
        CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    }
}

static void t_catalogs_out_of_scope_order_are_corrupt(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    store16(g_damaged + ALPHA_SECOND_CATALOG_AT, 0);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
    store16(g_damaged + ALPHA_SECOND_CATALOG_AT, 16);
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CORRUPT);
}

static void t_name_with_bytes_after_its_end_is_systems(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    g_damaged[ALPHA_AT + 40] = 'z';
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_SYSTEMS);
}

static void t_catalog_head_or_length_changed_in_body_is_catalog(ctest_t *test) {
    uint32_t bytes = pair_body(test);
    g_damaged[ALPHA_SECOND_CATALOG_AT + 8] ^= 1u;
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CATALOG);
    memcpy(g_damaged, g_body, bytes);
    g_damaged[ALPHA_SECOND_CATALOG_AT + 4] = 3;
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CATALOG);
    memcpy(g_damaged, g_body, bytes);
    g_damaged[ALPHA_SECOND_CATALOG_AT + 4] = 1;
    CHECK_EQ_U64(test, apply_damaged(bytes, 64), EVLINK_CATALOG);
}

CTEST_SUITE("evlink_identity",
            {"file_with_more_systems_than_build_is_systems", t_file_with_more_systems_than_build_is_systems},
            {"file_with_another_system_name_is_systems", t_file_with_another_system_name_is_systems},
            {"catalog_grown_by_new_build_opens", t_catalog_grown_by_new_build_opens},
            {"catalog_forked_by_new_build_is_catalog", t_catalog_forked_by_new_build_is_catalog},
            {"catalog_removed_by_new_build_is_catalog", t_catalog_removed_by_new_build_is_catalog},
            {"catalog_longer_in_file_than_build_is_catalog", t_catalog_longer_in_file_than_build_is_catalog},
            {"system_added_by_new_build_opens", t_system_added_by_new_build_opens},
            {"open_listing_fewer_systems_than_earlier_open_is_systems",
             t_open_listing_fewer_systems_than_earlier_open_is_systems},
            {"valid_body_applies_its_positions_routes_and_outlets",
             t_valid_body_applies_its_positions_routes_and_outlets},
            {"short_or_long_body_is_corrupt", t_short_or_long_body_is_corrupt},
            {"counts_above_caps_are_corrupt", t_counts_above_caps_are_corrupt},
            {"zero_fields_that_are_not_zero_are_corrupt", t_zero_fields_that_are_not_zero_are_corrupt},
            {"wrong_start_number_is_corrupt", t_wrong_start_number_is_corrupt},
            {"position_outside_the_file_part_is_corrupt", t_position_outside_the_file_part_is_corrupt},
            {"route_since_outside_the_file_part_is_corrupt", t_route_since_outside_the_file_part_is_corrupt},
            {"route_with_bad_system_numbers_is_corrupt", t_route_with_bad_system_numbers_is_corrupt},
            {"catalogs_out_of_scope_order_are_corrupt", t_catalogs_out_of_scope_order_are_corrupt},
            {"name_with_bytes_after_its_end_is_systems", t_name_with_bytes_after_its_end_is_systems},
            {"catalog_head_or_length_changed_in_body_is_catalog", t_catalog_head_or_length_changed_in_body_is_catalog})
