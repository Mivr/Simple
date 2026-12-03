#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { STREAM = 9, WIDE = IO_BLOB_PART_MAX, WIDE_PARTS = BLOBS_BYTES_MAX / WIDE, LAST = BLOBS_BYTES_MAX % WIDE };

static fx_record record;
static unsigned char whole[BLOBS_BYTES_MAX + 1];

static bool start(void) {
    fx_reset();
    return fx_start();
}

static bool part_at(uint64_t stream, uint32_t index, uint64_t offset, uint32_t bytes) {
    io_blob_part part = {.starts = fx_starts(), .stream = stream, .index = index, .bytes = bytes};
    record.system = INK;
    record.kind = KIND_PART;
    record.again = false;
    record.len = IO_BLOB_PART_BYTES + bytes;
    memcpy(record.bytes, &part, sizeof part);
    fx_content(stream, offset, bytes, record.bytes + sizeof part);
    return fx_deliver(&record);
}

static bool write_wide(uint64_t stream, uint32_t last) {
    bool taken = true;
    for (uint32_t index = 0; index < WIDE_PARTS; index++) taken = taken && part_at(stream, index, (uint64_t)index * WIDE, WIDE);
    return taken && part_at(stream, WIDE_PARTS, (uint64_t)WIDE_PARTS * WIDE, last);
}

static void t_the_largest_blob_from_parts_and_one_byte_more(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    CHECK(test, start());
    CHECK(test, write_wide(STREAM, LAST));
    CHECK(test, fx_close(INK, STREAM, WIDE_PARTS + 1, BLOBS_BYTES_MAX));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    fx_content(STREAM, 0, BLOBS_BYTES_MAX, whole);
    fx_hash(whole, BLOBS_BYTES_MAX, hash);
    CHECK(test, fx_reads_right(hash, whole, BLOBS_BYTES_MAX));
    CHECK(test, start());
    CHECK(test, write_wide(STREAM, LAST + 1));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK(test, fx_close(INK, STREAM, WIDE_PARTS + 1, BLOBS_BYTES_MAX + 1u));
    CHECK(test, fx_answered_once(INK, IO_STORED_LIMIT, STREAM, (uint64_t)WIDE_PARTS * WIDE));
    CHECK_EQ_U64(test, fx_count_files().finals, 0);
}

static void t_the_most_parts_and_one_more(ctest_t *test) {
    CHECK(test, start());
    for (uint32_t index = 0; index < BLOBS_PARTS_MAX; index++) CHECK(test, part_at(STREAM, index, index, 1));
    CHECK(test, fx_close(INK, STREAM, BLOBS_PARTS_MAX, BLOBS_PARTS_MAX));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK(test, start());
    for (uint32_t index = 0; index <= BLOBS_PARTS_MAX; index++) CHECK(test, part_at(STREAM, index, index, 1));
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK(test, fx_close(INK, STREAM, BLOBS_PARTS_MAX + 1, BLOBS_PARTS_MAX + 1));
    CHECK(test, fx_answered_once(INK, IO_STORED_LIMIT, STREAM, BLOBS_PARTS_MAX));
}

static void open_streams(ctest_t *test, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) CHECK(test, fx_part(index % 2 == 0 ? INK : PAD, index, 0, 8));
}

static bool drained(uint64_t wanted) {
    for (uint32_t round = 0; round < 32; round++) {
        if (!fx_run()) return false;
        fx_turn(false);
        if (fx_scribe[INK].stored + fx_scribe[PAD].stored >= wanted) return fx_run();
    }
    return false;
}

static void t_the_most_open_streams_and_one_more(ctest_t *test) {
    CHECK(test, start());
    open_streams(test, BLOBS_STREAMS + 1);
    CHECK_EQ_U64(test, fx_count_files().stagings, BLOBS_STREAMS);
    for (uint32_t index = 0; index <= BLOBS_STREAMS; index++) CHECK(test, fx_close(index % 2 == 0 ? INK : PAD, index, 1, 8));
    CHECK(test, drained(BLOBS_STREAMS));
    CHECK_EQ_U64(test, fx_scribe[INK].stored + fx_scribe[PAD].stored, BLOBS_STREAMS);
    CHECK_EQ_U64(test, fx_scribe[INK].failed + fx_scribe[PAD].failed, 1);
    CHECK_EQ_U64(test, fx_count_files().finals, BLOBS_STREAMS);
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
}

static void t_a_stream_never_closed_holds_its_slot_until_the_restart(ctest_t *test) {
    CHECK(test, start());
    open_streams(test, BLOBS_STREAMS);
    for (uint32_t turn = 0; turn < 8; turn++) fx_turn(false);
    CHECK(test, fx_part(INK, 100, 0, 8));
    CHECK_EQ_U64(test, fx_count_files().stagings, BLOBS_STREAMS);
    CHECK(test, fx_restart());
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK(test, fx_part(INK, 100, 0, 8));
    CHECK(test, fx_close(INK, 100, 1, 8));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
}

static void store_small(ctest_t *test, uint64_t stream) {
    CHECK(test, fx_part(PAD, stream, 0, 8));
    CHECK(test, fx_close(PAD, stream, 1, 8));
}

static void t_the_most_waiting_answers_and_one_more(ctest_t *test) {
    drv port;
    CHECK(test, start());
    port = fx_port();
    for (uint32_t index = 0; index < PAD_INBOX_INPUTS; index++) CHECK(test, fx_push_write(PAD, 500 + index, 1, 0));
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    for (uint64_t stream = 0; stream < BLOBS_ANSWERS + 2u; stream++) store_small(test, stream);
    CHECK_EQ_U64(test, port.idle_ms(port.self), 0);
    fx_turn(true);
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    CHECK_EQ_U64(test, fx_count_files().finals, BLOBS_ANSWERS + 2u);
    CHECK(test, drained(BLOBS_ANSWERS + 1u));
    for (uint32_t turn = 0; turn < 4; turn++) fx_turn(false);
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[PAD].stored, BLOBS_ANSWERS + 1u);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_stored.stream, BLOBS_ANSWERS);
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
}

static void t_waiting_answers_go_in_the_order_they_were_given(ctest_t *test) {
    CHECK(test, start());
    for (uint32_t index = 0; index < PAD_INBOX_INPUTS; index++) CHECK(test, fx_push_write(PAD, 500 + index, 1, 0));
    for (uint64_t stream = 0; stream < 5; stream++) store_small(test, stream);
    for (uint64_t answered = 0; answered < 5; answered++) {
        CHECK(test, fx_run());
        fx_turn(false);
    }
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[PAD].stored, 5);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_stored.stream, 4);
}

CTEST_SUITE("blobs_limits",
            {"the_largest_blob_from_parts_and_one_byte_more", t_the_largest_blob_from_parts_and_one_byte_more},
            {"the_most_parts_and_one_more", t_the_most_parts_and_one_more},
            {"the_most_open_streams_and_one_more", t_the_most_open_streams_and_one_more},
            {"a_stream_never_closed_holds_its_slot_until_the_restart",
             t_a_stream_never_closed_holds_its_slot_until_the_restart},
            {"the_most_waiting_answers_and_one_more", t_the_most_waiting_answers_and_one_more},
            {"waiting_answers_go_in_the_order_they_were_given", t_waiting_answers_go_in_the_order_they_were_given})
