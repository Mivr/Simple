#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { BODY_CAP = 1024, BEGUN = 1, ENDED = 2, ENDED_AT = 1000, ENDED_END = 1080 };

static kit_host g_host;
static evlink g_links;
static _Alignas(8) unsigned char g_windows[2 * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_mark[8 + 8 * 17];
static unsigned char g_open[BODY_CAP];
static uint32_t g_open_bytes;
static unsigned char g_payload[64];

static void fresh_links(ctest_t *test, bool replay) {
    const evplan *plan;
    evlink_args args;
    CHECK(test, link_kit_start());
    plan = kit_plan(0, &evlink_pair_application);
    CHECK_EQ_U64(test, evlink_kit_open(&g_host, plan), EVLINK_OK);
    g_open_bytes = evlink_body(&g_host.links, g_open, BODY_CAP);
    args = (evlink_args){plan, &g_host.file, g_windows, KIT_WINDOW_BYTES, replay};
    CHECK(test, evlink_init(&g_links, &args));
}

static evlink_rc apply_mark(uint64_t offset, uint64_t group, uint16_t systems, uint16_t state) {
    rawfile_record record;
    uint32_t bytes = 8u + 8u * systems;
    memset(g_mark, 0, sizeof g_mark);
    g_mark[0] = (unsigned char)systems;
    g_mark[2] = (unsigned char)state;
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_IMPORT;
    record.size = 16u + bytes;
    record.offset = offset;
    record.group = group;
    record.body = g_mark;
    record.body_bytes = bytes > sizeof g_mark ? (uint32_t)sizeof g_mark : bytes;
    return evlink_apply(&g_links, &record);
}

static evlink_rc apply_open(uint64_t offset) {
    rawfile_record record;
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_OPEN;
    record.size = 16u + g_open_bytes;
    record.offset = offset;
    record.group = offset;
    record.body = g_open;
    record.body_bytes = g_open_bytes;
    return evlink_apply(&g_links, &record);
}

static evlink_rc apply_stream(rawfile_type type, uint64_t offset, uint64_t group) {
    rawfile_record record;
    memset(&record, 0, sizeof record);
    record.type = type;
    record.system = 2;
    record.size = 48u + 16u;
    record.offset = offset;
    record.group = group;
    record.head.len = 16;
    record.head.kind = BETA_NOTE;
    record.head.seq = 1;
    record.payload = g_payload;
    record.origin = (rawfile_origin){1, 1, 64, 0};
    return evlink_apply(&g_links, &record);
}

static void t_begun_mark_first_at_byte_64_passes(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, g_links.import_state, BEGUN);
    CHECK_EQ_U64(test, evlink_import_end(&g_links), 0);
}

static void t_begun_mark_elsewhere_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(128, 128, 0, BEGUN), EVLINK_ORDER);
    CHECK_EQ_U64(test, apply_mark(72, 64, 0, BEGUN), EVLINK_ORDER);
    CHECK_EQ_U64(test, apply_open(64), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_ORDER);
    CHECK_EQ_U64(test, g_links.import_state, 0);
}

static void t_begun_mark_with_systems_is_corrupt(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 1, BEGUN), EVLINK_CORRUPT);
}

static void t_begun_mark_twice_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_ORDER);
}

static void t_ended_mark_without_begun_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 2, ENDED), EVLINK_ORDER);
    CHECK_EQ_U64(test, evlink_import_end(&g_links), 0);
}

static void t_ended_mark_twice_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 2, ENDED), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_END, ENDED_END, 2, ENDED), EVLINK_ORDER);
}

static void t_open_between_begun_and_ended_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_open(128), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 2, ENDED), EVLINK_ORDER);
}

static void t_ended_mark_sets_import_end_to_end_of_its_group(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 2, ENDED), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_import_end(&g_links), ENDED_END);
    CHECK_EQ_U64(test, g_links.import_state, ENDED);
}

static void t_ended_mark_not_first_of_its_group_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT - 64, 2, ENDED), EVLINK_ORDER);
}

static void t_record_inside_ended_group_is_order(ctest_t *test) {
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 2, ENDED), EVLINK_OK);
    CHECK_EQ_U64(test, apply_stream(RAWFILE_EVENT, ENDED_AT + 40, ENDED_AT), EVLINK_ORDER);
    CHECK_EQ_U64(test, apply_stream(RAWFILE_EVENT, ENDED_END, ENDED_END), EVLINK_OK);
}

static void t_damaged_import_body_is_corrupt(ctest_t *test) {
    rawfile_record record;
    fresh_links(test, false);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, 3), EVLINK_CORRUPT);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, 0), EVLINK_CORRUPT);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 17, ENDED), EVLINK_CORRUPT);
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_IMPORT;
    record.offset = ENDED_AT;
    record.group = ENDED_AT;
    record.body = g_mark;
    g_mark[0] = 2;
    g_mark[2] = ENDED;
    record.body_bytes = 16;
    CHECK_EQ_U64(test, evlink_apply(&g_links, &record), EVLINK_CORRUPT);
    record.body_bytes = 6;
    CHECK_EQ_U64(test, evlink_apply(&g_links, &record), EVLINK_CORRUPT);
    record.body_bytes = 24;
    g_mark[5] = 1;
    CHECK_EQ_U64(test, evlink_apply(&g_links, &record), EVLINK_CORRUPT);
    CHECK_EQ_U64(test, g_links.import_state, BEGUN);
}

static void t_last_step_group_is_never_inside_import(ctest_t *test) {
    fresh_links(test, true);
    CHECK_EQ_U64(test, apply_mark(64, 64, 0, BEGUN), EVLINK_OK);
    CHECK_EQ_U64(test, apply_stream(RAWFILE_EVENT, 128, 128), EVLINK_OK);
    CHECK_EQ_U64(test, apply_stream(RAWFILE_RECEIVED, 512, 512), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_links), 0);
    CHECK_EQ_U64(test, apply_mark(ENDED_AT, ENDED_AT, 2, ENDED), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_links), 0);
    CHECK(test, !evlink_prior_outlet(&g_links, BETA, EV_KIND_STEP_REFUSED));
    CHECK_EQ_U64(test, apply_stream(RAWFILE_EVENT, ENDED_END, ENDED_END), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_links), ENDED_END);
}

static void t_apply_refuses_null_and_ignores_other_records(ctest_t *test) {
    rawfile_record record;
    fresh_links(test, false);
    memset(&record, 0, sizeof record);
    record.type = RAWFILE_COMMIT;
    record.offset = 64;
    CHECK_EQ_U64(test, evlink_apply(NULL, &record), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_apply(&g_links, NULL), EVLINK_ARG);
    CHECK_EQ_U64(test, evlink_apply(&g_links, &record), EVLINK_OK);
    CHECK_EQ_U64(test, evlink_last_step_group(&g_links), 0);
}

CTEST_SUITE("evlink_import", {"begun_mark_first_at_byte_64_passes", t_begun_mark_first_at_byte_64_passes},
            {"begun_mark_elsewhere_is_order", t_begun_mark_elsewhere_is_order},
            {"begun_mark_with_systems_is_corrupt", t_begun_mark_with_systems_is_corrupt},
            {"begun_mark_twice_is_order", t_begun_mark_twice_is_order},
            {"ended_mark_without_begun_is_order", t_ended_mark_without_begun_is_order},
            {"ended_mark_twice_is_order", t_ended_mark_twice_is_order},
            {"open_between_begun_and_ended_is_order", t_open_between_begun_and_ended_is_order},
            {"ended_mark_sets_import_end_to_end_of_its_group", t_ended_mark_sets_import_end_to_end_of_its_group},
            {"ended_mark_not_first_of_its_group_is_order", t_ended_mark_not_first_of_its_group_is_order},
            {"record_inside_ended_group_is_order", t_record_inside_ended_group_is_order},
            {"damaged_import_body_is_corrupt", t_damaged_import_body_is_corrupt},
            {"last_step_group_is_never_inside_import", t_last_step_group_is_never_inside_import},
            {"apply_refuses_null_and_ignores_other_records", t_apply_refuses_null_and_ignores_other_records})
