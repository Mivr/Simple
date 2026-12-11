#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/rt/rawfile/tests/rawfile_fixture.h"
#include "lib/rt/rawfile/tests/rawfile_refkit.h"

enum { CLEAN_STEPS = 8, MAX_RECORDS = 16 };

typedef struct visit_log {
    uint32_t received;
    uint32_t resolved;
    uint32_t later_refused;
    bool probe_later;
} visit_log;

static rawfile g_file;
static _Alignas(8) unsigned char g_window[RAWFILE_MIN_WINDOW_BYTES];
static _Alignas(8) unsigned char g_commit[RAWFILE_COMMIT_BYTES];

static rawfile_record later_reference(const rawfile_record *record) {
    rawfile_record later = refkit_reference(record);
    later.origin.offset = REFKIT_GROUP_THREE;
    later.origin.seq = 3;
    later.origin.crc = refkit_crc_at(REFKIT_GROUP_THREE);
    later.head.time_us = 3000;
    later.group = UINT64_MAX;
    later.offset = UINT64_MAX;
    return later;
}

static bool resolve_visit(void *context, const rawfile_record *record) {
    visit_log *log = context;
    rawfile_record copy = *record;
    rawfile_record later;
    rawfile_rc result;
    if (record->type != RAWFILE_RECEIVED) return true;
    log->received++;
    result = rawfile_resolve(&g_file, &copy, refkit_window(), RAWFILE_ORIGIN_WINDOW_BYTES);
    if (result == RAWFILE_OK && memcmp(copy.payload, record->payload, record->head.len) == 0) log->resolved++;
    if (!log->probe_later) return true;
    later = later_reference(record);
    result = rawfile_resolve(&g_file, &later, refkit_window(), RAWFILE_ORIGIN_WINDOW_BYTES);
    if (result == RAWFILE_CORRUPT) log->later_refused++;
    return true;
}

static rawfile_rc reopen_resolving(visit_log *log) {
    rawfile_guard guard = {false};
    rawfile_opened opened;
    rawfile_open_args args = fixture_args(&guard, NULL);
    args.visit = resolve_visit;
    args.context = log;
    return rawfile_open(&g_file, &args, &opened);
}

static void t_resolve_inside_a_visit_reads_an_earlier_group(ctest_t *test) {
    visit_log log = {0, 0, 0, true};
    rawfile_record copy;
    rawfile_record later;
    CHECK(test, refkit_build(&g_file, 3));
    CHECK_EQ_U64(test, reopen_resolving(&log), RAWFILE_OK);
    CHECK_EQ_U64(test, log.received, 1);
    CHECK_EQ_U64(test, log.resolved, 1);
    CHECK_EQ_U64(test, log.later_refused, 1);
    CHECK(test, refkit_received(&g_file, &copy));
    later = later_reference(&copy);
    CHECK_EQ_U64(test, rawfile_resolve(&g_file, &later, refkit_window(), RAWFILE_ORIGIN_WINDOW_BYTES), RAWFILE_OK);
}

static void t_parse_gives_every_record_its_crc(ctest_t *test) {
    rawfile_cursor cursor;
    rawfile_record record;
    uint32_t count = 0;
    CHECK(test, refkit_build(&g_file, 3));
    CHECK(test, rawfile_cursor_init(&cursor, g_window, sizeof g_window, REFKIT_FIRST_AT));
    while (count < MAX_RECORDS && rawfile_next(&g_file, &cursor, &record) == RAWFILE_OK) {
        CHECK_EQ_U64(test, record.crc, refkit_crc_at(record.offset));
        CHECK(test, record.crc != 0);
        count++;
    }
    CHECK_EQ_U64(test, count, 5);
    CHECK(test, fixture_read(REFKIT_COMMIT_ONE_AT, g_commit, sizeof g_commit));
    CHECK(test, rawfile_parse(g_commit, sizeof g_commit, REFKIT_COMMIT_ONE_AT, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_COMMIT);
    CHECK_EQ_U64(test, record.crc, refkit_crc_at(REFKIT_COMMIT_ONE_AT));
}

static rawfile_rc commit_dying_at(uint64_t step) {
    rawfile_rc result;
    if (!fixture_start() || !refkit_build_with(&g_file, 0, fixture_port())) return RAWFILE_ARG;
    if (!fixture_fault(SIMFS_FAULT_DIE, step)) return RAWFILE_ARG;
    result = refkit_commit_group(&g_file, 1);
    if (result != RAWFILE_OK) return result;
    return refkit_commit_group(&g_file, 2);
}

static void t_a_reference_is_never_committed_before_its_origin(ctest_t *test) {
    visit_log log;
    rawfile_rc result;
    uint64_t step;
    for (step = 1; step <= CLEAN_STEPS + 1u; step++) {
        memset(&log, 0, sizeof log);
        result = commit_dying_at(step);
        CHECK_EQ_U64(test, result, step <= CLEAN_STEPS ? RAWFILE_IO : RAWFILE_OK);
        CHECK(test, simfs_revive(fixture_fs()));
        CHECK_EQ_U64(test, reopen_resolving(&log), RAWFILE_OK);
        CHECK_EQ_U64(test, log.resolved, log.received);
        CHECK_EQ_U64(test, log.received, step >= CLEAN_STEPS ? 1u : 0u);
    }
}

CTEST_SUITE("rawfile_reference",
            {"resolve_inside_a_visit_reads_an_earlier_group", t_resolve_inside_a_visit_reads_an_earlier_group},
            {"parse_gives_every_record_its_crc", t_parse_gives_every_record_its_crc},
            {"a_reference_is_never_committed_before_its_origin", t_a_reference_is_never_committed_before_its_origin})
