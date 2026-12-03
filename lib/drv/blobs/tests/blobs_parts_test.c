#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { PART = FIXTURE_PART_BYTES, STREAM = 7 };

static bool start(void) {
    fx_reset();
    return fx_start();
}

static void write_three(ctest_t *test, uint16_t system, uint64_t stream) {
    for (uint32_t index = 0; index < 3; index++) CHECK(test, fx_part(system, stream, index, PART));
}

static void check_nothing_stored(ctest_t *test) {
    fx_census census = fx_count_files();
    CHECK_EQ_U64(test, fx_queued(INK) + fx_queued(PAD), 0);
    CHECK_EQ_U64(test, census.finals, 0);
    CHECK_EQ_U64(test, census.stagings, 0);
    CHECK_EQ_U64(test, census.unsound, 0);
    CHECK_EQ_U64(test, fx_bad_names, 0);
}

static void t_a_stream_in_order_is_stored_and_answered(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    io_blob_stored stored;
    CHECK(test, start());
    write_three(test, INK, STREAM);
    CHECK_EQ_U64(test, fx_count_files().stagings, 1);
    CHECK(test, fx_close(INK, STREAM, 3, 3 * PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK(test, fx_run());
    stored = fx_scribe[INK].last_stored;
    fx_stream_hash(STREAM, 3 * PART, hash);
    CHECK_EQ_U64(test, fx_scribe[INK].stored, 1);
    CHECK_EQ_U64(test, stored.stream, STREAM);
    CHECK_EQ_U64(test, stored.bytes, 3 * PART);
    CHECK_EQ_U64(test, stored.system, INK + 1);
    CHECK_EQ_U64(test, stored.source, IO_SOURCE_PARTS);
    CHECK_EQ_MEM(test, stored.hash, IO_HASH_BYTES, hash, IO_HASH_BYTES);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.found, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.bytes, 3 * PART);
    CHECK_EQ_U64(test, fx_count_files().finals, 1);
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK_EQ_U64(test, fx_bad_names, 0);
}

static void t_parts_out_of_order_store_nothing(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, fx_part(INK, STREAM, 2, PART));
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, fx_close(INK, STREAM, 3, 3 * PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, PART));
    check_nothing_stored(test);
}

static void repeat_part(ctest_t *test, uint32_t repeated) {
    CHECK(test, start());
    for (uint32_t index = 0; index <= repeated; index++) CHECK(test, fx_part(INK, STREAM, index, PART));
    CHECK(test, fx_part(INK, STREAM, repeated, PART));
    CHECK(test, fx_close(INK, STREAM, repeated + 1u, (repeated + 1u) * PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, (repeated + 1u) * PART));
    check_nothing_stored(test);
}

static void t_a_repeated_part_stores_nothing(ctest_t *test) {
    repeat_part(test, 1);
    repeat_part(test, 0);
}

static void t_a_part_for_a_stream_not_open_is_ignored(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, fx_part(INK, STREAM, 2, PART));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    check_nothing_stored(test);
}

static void t_a_close_for_a_stream_not_open_is_ignored(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, fx_close(INK, STREAM, 0, 0));
    CHECK(test, fx_close(INK, STREAM, 1, PART));
    check_nothing_stored(test);
}

static void close_and_expect_refusal(ctest_t *test, uint32_t parts, uint64_t bytes) {
    CHECK(test, start());
    write_three(test, INK, STREAM);
    CHECK(test, fx_close(INK, STREAM, parts, bytes));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, 3 * PART));
    check_nothing_stored(test);
}

static void t_a_close_with_a_size_mismatch_stores_nothing(ctest_t *test) {
    close_and_expect_refusal(test, 3, 3 * PART - 1);
    close_and_expect_refusal(test, 3, 3 * PART + 1);
    close_and_expect_refusal(test, 3, 0);
    close_and_expect_refusal(test, 3, UINT64_MAX);
}

static void t_a_close_with_a_parts_mismatch_stores_nothing(ctest_t *test) {
    close_and_expect_refusal(test, 2, 3 * PART);
    close_and_expect_refusal(test, 4, 3 * PART);
    close_and_expect_refusal(test, UINT32_MAX, 3 * PART);
}

static void deliver_changed_close(ctest_t *test, uint32_t len, uint32_t reserved, uint64_t starts) {
    static fx_record record;
    io_blob_close close;
    CHECK(test, start());
    write_three(test, INK, STREAM);
    record.system = INK;
    fx_close_record(&record, STREAM, 3, 3 * PART);
    memcpy(&close, record.bytes, sizeof close);
    close.reserved = reserved;
    close.starts = starts;
    memcpy(record.bytes, &close, sizeof close);
    record.len = len;
    CHECK(test, fx_deliver(&record));
    CHECK(test, fx_close(INK, STREAM, 3, 3 * PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, 3 * PART));
    check_nothing_stored(test);
}

static void t_a_malformed_close_ends_the_stream_with_a_refusal(ctest_t *test) {
    deliver_changed_close(test, IO_BLOB_CLOSE_BYTES, 1, 1);
    deliver_changed_close(test, IO_BLOB_CLOSE_BYTES, 0, 2);
    deliver_changed_close(test, IO_BLOB_CLOSE_BYTES, 0, 0);
    deliver_changed_close(test, IO_BLOB_CLOSE_BYTES + 8, 0, 1);
}

static void deliver_changed_part(ctest_t *test, uint32_t len, uint32_t bytes, uint64_t starts) {
    static fx_record record;
    io_blob_part part;
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    record.system = INK;
    fx_part_record(&record, STREAM, 1, PART);
    memcpy(&part, record.bytes, sizeof part);
    part.bytes = bytes;
    part.starts = starts;
    memcpy(record.bytes, &part, sizeof part);
    record.len = len;
    CHECK(test, fx_deliver(&record));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, PART));
    check_nothing_stored(test);
}

static void t_a_malformed_part_ends_the_stream(ctest_t *test) {
    deliver_changed_part(test, IO_BLOB_PART_BYTES + PART, PART + 1, 1);
    deliver_changed_part(test, IO_BLOB_PART_BYTES, 0, 1);
    deliver_changed_part(test, IO_BLOB_PART_BYTES + PART, 0, 1);
    deliver_changed_part(test, IO_BLOB_PART_BYTES + PART, IO_BLOB_PART_MAX + 1u, 1);
    deliver_changed_part(test, IO_BLOB_PART_BYTES + PART, UINT32_MAX, 1);
    deliver_changed_part(test, IO_BLOB_PART_BYTES + PART, PART, 2);
    deliver_changed_part(test, IO_BLOB_PART_BYTES + PART, PART, 0);
}

static void t_a_record_shorter_than_its_fixed_part_is_ignored(ctest_t *test) {
    static fx_record record;
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    record.system = INK;
    fx_part_record(&record, STREAM, 1, PART);
    record.len = IO_BLOB_PART_BYTES - 1u;
    CHECK(test, fx_deliver(&record));
    fx_close_record(&record, STREAM, 1, PART);
    record.len = IO_BLOB_CLOSE_BYTES - 1u;
    CHECK(test, fx_deliver(&record));
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
}

CTEST_SUITE("blobs_parts",
            {"a_stream_in_order_is_stored_and_answered", t_a_stream_in_order_is_stored_and_answered},
            {"parts_out_of_order_store_nothing", t_parts_out_of_order_store_nothing},
            {"a_repeated_part_stores_nothing", t_a_repeated_part_stores_nothing},
            {"a_part_for_a_stream_not_open_is_ignored", t_a_part_for_a_stream_not_open_is_ignored},
            {"a_close_for_a_stream_not_open_is_ignored", t_a_close_for_a_stream_not_open_is_ignored},
            {"a_close_with_a_size_mismatch_stores_nothing", t_a_close_with_a_size_mismatch_stores_nothing},
            {"a_close_with_a_parts_mismatch_stores_nothing", t_a_close_with_a_parts_mismatch_stores_nothing},
            {"a_malformed_close_ends_the_stream_with_a_refusal", t_a_malformed_close_ends_the_stream_with_a_refusal},
            {"a_malformed_part_ends_the_stream", t_a_malformed_part_ends_the_stream},
            {"a_record_shorter_than_its_fixed_part_is_ignored", t_a_record_shorter_than_its_fixed_part_is_ignored})
