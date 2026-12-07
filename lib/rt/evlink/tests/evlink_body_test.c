#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { EXPECTED_CAP = 20000, RECORDS_CAP = 64, NAME_FIELD = 48 };

static kit_host g_host;
static unsigned char g_expected[EXPECTED_CAP];
static unsigned char g_written[EXPECTED_CAP];
static unsigned char g_on_disk[EXPECTED_CAP];
static uint32_t g_length;
static kit_record g_records[RECORDS_CAP];

static void expect_bytes(uint64_t value, uint32_t count) {
    uint32_t index;
    for (index = 0; index < count; index++) g_expected[g_length++] = (unsigned char)((value >> (8 * index)) & 0xFFu);
}

static void expect_name(const char *name) {
    size_t length = strlen(name);
    memset(g_expected + g_length, 0, NAME_FIELD);
    memcpy(g_expected + g_length, name, length);
    g_length += NAME_FIELD;
}

static void expect_catalog(const ev_catalog *catalog, uint16_t scope) {
    uint8_t head[EVCAT_HASH_BYTES];
    memset(head, 0, sizeof head);
    evcat_head(catalog, catalog->entry_count, head);
    expect_bytes(scope, 2);
    expect_bytes(0, 2);
    expect_bytes(catalog->entry_count, 4);
    memcpy(g_expected + g_length, head, sizeof head);
    g_length += EVCAT_HASH_BYTES;
}

static void expect_system_head(const char *name, uint16_t catalogs, uint16_t outlets) {
    expect_name(name);
    expect_bytes(64, 8);
    expect_bytes(catalogs, 2);
    expect_bytes(outlets, 2);
    expect_bytes(0, 4);
}

static void expect_route(uint16_t from, uint16_t from_kind, uint16_t into, uint16_t into_kind) {
    expect_bytes(from, 2);
    expect_bytes(from_kind, 2);
    expect_bytes(into, 2);
    expect_bytes(into_kind, 2);
    expect_bytes(64, 8);
}

static uint32_t written_open(ctest_t *test, const ev_application *application) {
    const evplan *plan;
    uint32_t count;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, application);
    CHECK(test, plan != NULL);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    count = evlink_kit_records(g_records, RECORDS_CAP);
    CHECK_EQ_U64(test, count, 1);
    CHECK_EQ_U64(test, g_records[0].type, RAWFILE_OPEN);
    CHECK_EQ_U64(test, g_records[0].offset, 64);
    CHECK(test, evlink_kit_read(64 + 16, g_on_disk, g_records[0].size - 16));
    return evlink_body(&g_host.links, g_written, EXPECTED_CAP);
}

static void expect_shape(void) {
    const ev_system *kiosk = shape_application.systems[0];
    const ev_system *tally = shape_application.systems[1];
    g_length = 0;
    expect_bytes(2, 2);
    expect_bytes(4, 2);
    expect_bytes(0, 4);
    expect_bytes(1, 8);
    expect_system_head("kiosk", 3, 1);
    expect_catalog(&ev_rt_catalog, 0);
    expect_catalog(kiosk->subsystems[0].catalog, 1);
    expect_catalog(kiosk->foreign, 15);
    expect_bytes(4097, 2);
    expect_bytes(0, 6);
    expect_system_head("tally", 2, 0);
    expect_catalog(&ev_rt_catalog, 0);
    expect_catalog(tally->subsystems[0].catalog, 1);
    expect_route(1, 61440, 2, 4096);
    expect_route(2, 4097, 1, 61441);
    expect_route(2, 4098, 1, 61442);
    expect_route(2, 4099, 1, 61443);
}

static void t_open_body_of_demo_shape_is_416_bytes_and_record_432(ctest_t *test) {
    uint32_t bytes = written_open(test, &shape_application);
    expect_shape();
    CHECK_EQ_U64(test, bytes, 416);
    CHECK_EQ_U64(test, g_length, 416);
    CHECK_EQ_U64(test, g_records[0].size, 432);
    CHECK_EQ_MEM(test, g_written, bytes, g_expected, g_length);
    CHECK_EQ_MEM(test, g_on_disk, bytes, g_expected, g_length);
}

static void expect_wide(void) {
    const ev_application *wide = evlink_wide_application();
    uint16_t index;
    uint16_t scope;
    g_length = 0;
    expect_bytes(WIDE_SYSTEMS, 2);
    expect_bytes(WIDE_ROUTES, 2);
    expect_bytes(0, 4);
    expect_bytes(1, 8);
    for (index = 0; index < WIDE_SYSTEMS; index++) {
        const ev_system *system = wide->systems[index];
        expect_system_head(wide_system_name(index), 7, WIDE_OUTLETS);
        expect_catalog(&ev_rt_catalog, 0);
        for (scope = 1; scope <= WIDE_SUBSYSTEMS; scope++) expect_catalog(system->subsystems[scope - 1].catalog, scope);
        expect_catalog(system->foreign, 15);
        for (scope = 0; scope < WIDE_OUTLETS; scope++) expect_bytes(4096, 2);
    }
    for (index = 0; index < WIDE_ROUTES; index++) {
        const ev_route *route = &wide->routes[index];
        expect_route((uint16_t)(route->from + 1), route->from_kind, (uint16_t)(route->into + 1), route->into_kind);
    }
}

static void t_open_body_largest_is_17808_bytes(ctest_t *test) {
    uint32_t bytes = written_open(test, evlink_wide_application());
    expect_wide();
    CHECK_EQ_U64(test, strlen(wide_system_name(0)), WIDE_NAME_BYTES);
    CHECK_EQ_U64(test, bytes, 17808);
    CHECK_EQ_U64(test, g_length, 17808);
    CHECK_EQ_U64(test, g_records[0].size, 17824);
    CHECK_EQ_MEM(test, g_written, bytes, g_expected, g_length);
    CHECK_EQ_MEM(test, g_on_disk, bytes, g_expected, g_length);
}

static void t_open_body_largest_reopens_in_its_build(ctest_t *test) {
    const evplan *plan;
    written_open(test, evlink_wide_application());
    plan = kit_plan(0, evlink_wide_application());
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 2);
    CHECK_EQ_U64(test, g_host.links.route_count, WIDE_ROUTES);
    CHECK_EQ_U64(test, g_host.links.routes[WIDE_ROUTES - 1].since, 64);
    CHECK_EQ_U64(test, g_host.links.latest[WIDE_SYSTEMS - 1].count, WIDE_OUTLETS);
}

static void t_open_body_smallest_is_16_bytes(ctest_t *test) {
    uint32_t bytes = written_open(test, &empty_application);
    g_length = 0;
    expect_bytes(0, 8);
    expect_bytes(1, 8);
    CHECK_EQ_U64(test, bytes, 16);
    CHECK_EQ_U64(test, g_records[0].size, 32);
    CHECK_EQ_MEM(test, g_written, bytes, g_expected, g_length);
    CHECK_EQ_MEM(test, g_on_disk, bytes, g_expected, g_length);
}

static void t_open_body_too_small_cap_writes_nothing(ctest_t *test) {
    uint32_t bytes = written_open(test, &shape_application);
    memset(g_written, 0xEE, sizeof g_written);
    CHECK_EQ_U64(test, evlink_body(&g_host.links, g_written, bytes - 1), 0);
    CHECK_EQ_U64(test, g_written[0], 0xEE);
    CHECK_EQ_U64(test, evlink_body(&g_host.links, g_written, bytes), bytes);
}

static void t_open_body_null_arguments_write_nothing(ctest_t *test) {
    written_open(test, &shape_application);
    CHECK_EQ_U64(test, evlink_body(NULL, g_written, EXPECTED_CAP), 0);
    CHECK_EQ_U64(test, evlink_body(&g_host.links, NULL, EXPECTED_CAP), 0);
}

static void t_open_body_carries_the_coming_start_number(ctest_t *test) {
    const evplan *plan;
    written_open(test, &shape_application);
    plan = kit_plan(0, &shape_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_body(&g_host.links, g_written, EXPECTED_CAP), 416);
    CHECK_EQ_U64(test, g_written[8], 3);
    CHECK_EQ_U64(test, evlink_starts(&g_host.links), 3);
}

CTEST_SUITE("evlink_body", {"open_body_of_demo_shape_is_416_bytes_and_record_432",
                            t_open_body_of_demo_shape_is_416_bytes_and_record_432},
            {"open_body_largest_is_17808_bytes", t_open_body_largest_is_17808_bytes},
            {"open_body_largest_reopens_in_its_build", t_open_body_largest_reopens_in_its_build},
            {"open_body_smallest_is_16_bytes", t_open_body_smallest_is_16_bytes},
            {"open_body_too_small_cap_writes_nothing", t_open_body_too_small_cap_writes_nothing},
            {"open_body_null_arguments_write_nothing", t_open_body_null_arguments_write_nothing},
            {"open_body_carries_the_coming_start_number", t_open_body_carries_the_coming_start_number})
