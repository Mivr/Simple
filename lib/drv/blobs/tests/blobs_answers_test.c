#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum {
    PART = FIXTURE_PART_BYTES,
    STREAM = 31,
    OTHER_STREAM = 32,
    WIDE = IO_BLOB_PART_MAX,
    WIDE_PARTS = BLOBS_BYTES_MAX / WIDE,
    HALF_IDLE_MS = BLOBS_STREAM_IDLE_MS / 2,
    PART_EVERY_MS = 100000,
    QUIET_PARTS = 5
};

static fx_record record;

static bool start(void) {
    fx_reset();
    return fx_start();
}

static bool part_of_kind(uint16_t kind, uint64_t stream, uint32_t index, uint32_t bytes) {
    record.system = INK;
    fx_part_record(&record, stream, index, bytes);
    record.kind = kind;
    return fx_deliver(&record);
}

static void a_disk_failure(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    fx_fault(SIMFS_FAULT_FSYNC_IO, 1);
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    fx_fault(SIMFS_FAULT_NONE, 0);
    CHECK(test, fx_answered_once(INK, IO_STORED_DISK, STREAM, PART));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
}

static void a_blob_too_large(ctest_t *test) {
    CHECK(test, start());
    for (uint32_t index = 0; index < WIDE_PARTS; index++) CHECK(test, fx_part(INK, STREAM, index, WIDE));
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK(test, fx_part(INK, STREAM, WIDE_PARTS, BLOBS_BYTES_MAX % WIDE + 1u));
    CHECK(test, fx_answered_once(INK, IO_STORED_LIMIT, STREAM, (uint64_t)WIDE_PARTS * WIDE));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
}

static void too_many_parts(ctest_t *test) {
    CHECK(test, start());
    for (uint32_t index = 0; index < BLOBS_PARTS_MAX; index++) CHECK(test, fx_part(INK, STREAM, index, 1));
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK(test, fx_part(INK, STREAM, BLOBS_PARTS_MAX, 1));
    CHECK(test, fx_answered_once(INK, IO_STORED_LIMIT, STREAM, BLOBS_PARTS_MAX));
}

static void too_many_streams(ctest_t *test) {
    CHECK(test, start());
    for (uint64_t stream = 0; stream < BLOBS_STREAMS; stream++) CHECK(test, fx_part(PAD, stream, 0, PART));
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_LIMIT, STREAM, 0));
    CHECK_EQ_U64(test, fx_count_files().stagings, BLOBS_STREAMS);
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    CHECK_EQ_U64(test, fx_queued(INK), 0);
}

static void a_bad_field(ctest_t *test) {
    io_blob_part part;
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    record.system = INK;
    fx_part_record(&record, STREAM, 1, PART);
    memcpy(&part, record.bytes, sizeof part);
    part.starts = fx_starts() + 1u;
    memcpy(record.bytes, &part, sizeof part);
    CHECK(test, fx_deliver(&record));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, PART));
    CHECK(test, start());
    record.system = INK;
    fx_part_record(&record, STREAM, 0, PART);
    record.len--;
    CHECK(test, fx_deliver(&record));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, STREAM, 0));
}

static void an_expired_stream(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    fx_turn_after(BLOBS_STREAM_IDLE_MS, false);
    CHECK(test, fx_answered_once(INK, IO_STORED_EXPIRED, STREAM, 2 * PART));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK(test, fx_close(INK, STREAM, 2, 2 * PART));
    CHECK_EQ_U64(test, fx_queued(INK), 0);
}

static void t_each_known_failure_is_answered_at_once(ctest_t *test) {
    a_disk_failure(test);
    a_blob_too_large(test);
    too_many_parts(test);
    too_many_streams(test);
    a_bad_field(test);
    an_expired_stream(test);
    CHECK_EQ_U64(test, fx_count_files().finals, 0);
    CHECK_EQ_U64(test, fx_bad_names, 0);
}

static void t_a_failure_answers_the_subsystem_whose_row_took_it(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, part_of_kind(OTHER_PART, STREAM, 0, PART));
    CHECK(test, part_of_kind(OTHER_PART, STREAM, 2, PART));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_ledger.answers, 1);
    CHECK_EQ_U64(test, fx_ledger.last_stored.outcome, IO_STORED_REFUSED);
    CHECK_EQ_U64(test, fx_ledger.last_stored.stream, STREAM);
    CHECK_EQ_U64(test, fx_ledger.last_stored.system, INK + 1u);
    CHECK_EQ_U64(test, fx_ledger.last_stored.source, IO_SOURCE_PARTS);
    CHECK_EQ_U64(test, fx_scribe[INK].stored + fx_scribe[INK].failed, 0);
    CHECK_EQ_U64(test, fx_bad_answers, 0);
}

static void deliver_again(uint64_t stream, uint32_t index) {
    record.system = INK;
    fx_part_record(&record, stream, index, PART);
    record.again = true;
    (void)fx_deliver(&record);
}

static void parts_of_keys_never_open(ctest_t *test) {
    CHECK(test, fx_part(INK, STREAM, 1, PART));
    CHECK(test, fx_close(INK, STREAM, 1, PART));
    deliver_again(OTHER_STREAM, 0);
    deliver_again(OTHER_STREAM, 1);
    CHECK(test, fx_part(INK, OTHER_STREAM, 0, PART));
    CHECK(test, part_of_kind(OTHER_PART, OTHER_STREAM, 1, PART));
    record.len = IO_BLOB_PART_BYTES - 1u;
    CHECK(test, fx_deliver(&record));
    CHECK_EQ_U64(test, fx_queued(INK), 0);
}

static void t_a_part_of_a_key_not_open_is_answered_by_nothing(ctest_t *test) {
    CHECK(test, start());
    parts_of_keys_never_open(test);
    CHECK(test, fx_part(INK, OTHER_STREAM, 3, PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_REFUSED, OTHER_STREAM, PART));
    CHECK(test, fx_part(INK, OTHER_STREAM, 1, PART));
    CHECK(test, fx_part(INK, OTHER_STREAM, 2, PART));
    CHECK(test, fx_close(INK, OTHER_STREAM, 3, 3 * PART));
    fx_turn_after(BLOBS_STREAM_IDLE_MS, false);
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[INK].failed, 1);
    CHECK_EQ_U64(test, fx_ledger.answers, 0);
}

static void t_a_stream_left_open_ends_after_120_s_and_its_slot_serves_another(ctest_t *test) {
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    fx_turn_after(HALF_IDLE_MS, false);
    for (uint64_t stream = 1; stream < BLOBS_STREAMS; stream++) CHECK(test, fx_part(PAD, stream, 0, PART));
    fx_turn_after(HALF_IDLE_MS - 1u, true);
    CHECK_EQ_U64(test, fx_queued(INK), 0);
    fx_turn_after(1, true);
    CHECK(test, fx_answered_once(INK, IO_STORED_EXPIRED, STREAM, PART));
    CHECK_EQ_U64(test, fx_count_files().stagings, BLOBS_STREAMS - 1u);
    CHECK(test, fx_part(INK, OTHER_STREAM, 0, PART));
    CHECK(test, fx_close(INK, OTHER_STREAM, 1, PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_OK, OTHER_STREAM, PART));
    fx_turn_after(HALF_IDLE_MS, false);
    CHECK_EQ_U64(test, fx_queued(PAD), PAD_INBOX_INPUTS);
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
}

static void t_a_stream_with_a_part_every_100_s_stays_open(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    CHECK(test, start());
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    for (uint32_t index = 1; index <= QUIET_PARTS; index++) {
        fx_turn_after(PART_EVERY_MS, false);
        CHECK_EQ_U64(test, fx_queued(INK), 0);
        CHECK(test, fx_part(INK, STREAM, index, PART));
    }
    fx_turn_after(PART_EVERY_MS, false);
    CHECK(test, fx_close(INK, STREAM, QUIET_PARTS + 1u, (QUIET_PARTS + 1u) * PART));
    CHECK(test, fx_answered_once(INK, IO_STORED_OK, STREAM, (QUIET_PARTS + 1u) * PART));
    fx_stream_hash(STREAM, (QUIET_PARTS + 1u) * PART, hash);
    CHECK_EQ_MEM(test, fx_scribe[INK].last_stored.hash, IO_HASH_BYTES, hash, IO_HASH_BYTES);
}

static void t_the_driver_wants_a_turn_when_the_oldest_stream_is_due(ctest_t *test) {
    drv port;
    CHECK(test, start());
    port = fx_port();
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    CHECK(test, fx_part(INK, STREAM, 0, PART));
    CHECK_EQ_U64(test, port.idle_ms(port.self), BLOBS_STREAM_IDLE_MS);
    fx_turn_after(HALF_IDLE_MS, false);
    CHECK(test, fx_part(INK, OTHER_STREAM, 0, PART));
    CHECK_EQ_U64(test, port.idle_ms(port.self), BLOBS_STREAM_IDLE_MS - HALF_IDLE_MS);
    fx_turn_after(1, true);
    CHECK_EQ_U64(test, port.idle_ms(port.self), BLOBS_STREAM_IDLE_MS - HALF_IDLE_MS - 1u);
    fx_turn_after(UINT32_MAX, true);
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    fx_turn(false);
    CHECK_EQ_U64(test, fx_queued(INK), 2);
}

CTEST_SUITE("blobs_answers",
            {"each_known_failure_is_answered_at_once", t_each_known_failure_is_answered_at_once},
            {"a_failure_answers_the_subsystem_whose_row_took_it", t_a_failure_answers_the_subsystem_whose_row_took_it},
            {"a_part_of_a_key_not_open_is_answered_by_nothing", t_a_part_of_a_key_not_open_is_answered_by_nothing},
            {"a_stream_left_open_ends_after_120_s_and_its_slot_serves_another",
             t_a_stream_left_open_ends_after_120_s_and_its_slot_serves_another},
            {"a_stream_with_a_part_every_100_s_stays_open", t_a_stream_with_a_part_every_100_s_stays_open},
            {"the_driver_wants_a_turn_when_the_oldest_stream_is_due",
             t_the_driver_wants_a_turn_when_the_oldest_stream_is_due})
