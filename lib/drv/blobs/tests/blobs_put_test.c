#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { BODY = 300, SEED = 21, NO_ROW_SYSTEM = 5 };

static unsigned char body[BLOBS_BYTES_MAX + 1];

static bool start(void) {
    fx_reset();
    return fx_start();
}

static blobs_put_request request(uint16_t system, uint64_t len) {
    blobs_put_request put;
    memset(&put, 0, sizeof put);
    put.system = system;
    put.kind = KIND_STORED;
    put.source = IO_SOURCE_DRIVER;
    put.stream = 77;
    put.bytes = body;
    put.len = len;
    fx_content(SEED, 0, (uint32_t)(len > BLOBS_BYTES_MAX ? BLOBS_BYTES_MAX + 1u : len), body);
    return put;
}

static void t_a_put_stores_the_bytes_under_their_hash_and_answers(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    unsigned char expected[IO_HASH_BYTES];
    blobs_put_request put;
    io_blob_stored stored;
    CHECK(test, start());
    put = request(INK, BODY);
    CHECK(test, blobs_put(&fx_store, &put, hash));
    fx_hash(body, BODY, expected);
    CHECK_EQ_MEM(test, hash, IO_HASH_BYTES, expected, IO_HASH_BYTES);
    CHECK(test, fx_file_is(hash, body, BODY));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK(test, fx_run());
    stored = fx_scribe[INK].last_stored;
    CHECK_EQ_U64(test, stored.stream, 77);
    CHECK_EQ_U64(test, stored.bytes, BODY);
    CHECK_EQ_U64(test, stored.system, INK + 1);
    CHECK_EQ_U64(test, stored.source, IO_SOURCE_DRIVER);
    CHECK_EQ_MEM(test, stored.hash, IO_HASH_BYTES, expected, IO_HASH_BYTES);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.found, 1);
    CHECK_EQ_U64(test, fx_scribe[PAD].stored, 0);
}

static bool deliver_body_as_parts(uint64_t stream) {
    static fx_record record;
    io_blob_part part = {.starts = fx_starts(), .stream = stream, .index = 0, .bytes = BODY};
    io_blob_close close = {.starts = fx_starts(), .stream = stream, .parts = 1, .bytes = BODY};
    record = (fx_record){.system = INK, .kind = KIND_PART, .len = IO_BLOB_PART_BYTES + BODY};
    memcpy(record.bytes, &part, sizeof part);
    memcpy(record.bytes + sizeof part, body, BODY);
    if (!fx_deliver(&record)) return false;
    record = (fx_record){.system = INK, .kind = KIND_CLOSE, .len = IO_BLOB_CLOSE_BYTES};
    memcpy(record.bytes, &close, sizeof close);
    return fx_deliver(&record);
}

static void t_the_same_content_stored_again_writes_nothing_and_answers(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put;
    uint64_t steps;
    CHECK(test, start());
    put = request(INK, BODY);
    CHECK(test, blobs_put(&fx_store, &put, hash));
    steps = simfs_steps(&fx_blob_fs);
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs), steps);
    CHECK_EQ_U64(test, fx_queued(INK), 2);
    CHECK(test, deliver_body_as_parts(3));
    CHECK_EQ_U64(test, fx_queued(INK), 3);
    CHECK_EQ_U64(test, fx_count_files().finals, 1);
    CHECK_EQ_U64(test, fx_count_files().stagings, 0);
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs) - steps, 3 + 2);
    CHECK(test, fx_reads_right(hash, body, BODY));
}

static void t_the_largest_put_and_one_byte_more(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put;
    CHECK(test, start());
    put = request(INK, BLOBS_BYTES_MAX);
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK(test, fx_reads_right(hash, body, BLOBS_BYTES_MAX));
    CHECK(test, start());
    put = request(INK, BLOBS_BYTES_MAX + 1u);
    CHECK(test, !blobs_put(&fx_store, &put, hash));
    put.len = UINT64_MAX;
    CHECK(test, !blobs_put(&fx_store, &put, hash));
    CHECK_EQ_U64(test, fx_count_files().finals, 0);
    CHECK_EQ_U64(test, fx_queued(INK), 0);
}

static void t_an_empty_put_stores_the_empty_blob(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    unsigned char expected[IO_HASH_BYTES];
    uint32_t bytes = 1;
    blobs_put_request put;
    CHECK(test, start());
    put = request(INK, 0);
    put.bytes = NULL;
    CHECK(test, blobs_put(&fx_store, &put, hash));
    fx_hash(body, 0, expected);
    CHECK_EQ_MEM(test, hash, IO_HASH_BYTES, expected, IO_HASH_BYTES);
    CHECK(test, blobs_window(&fx_store, hash, &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, fx_queued(INK), 1);
}

static void refused(ctest_t *test, const blobs_put_request *put) {
    unsigned char hash[IO_HASH_BYTES] = {0};
    unsigned char untouched[IO_HASH_BYTES] = {0};
    CHECK(test, !blobs_put(&fx_store, put, hash));
    CHECK_EQ_MEM(test, hash, IO_HASH_BYTES, untouched, IO_HASH_BYTES);
}

static void t_a_put_with_a_field_out_of_range_is_refused(ctest_t *test) {
    blobs_put_request put;
    CHECK(test, start());
    put = request(EV_MAX_SYSTEMS, BODY);
    refused(test, &put);
    put = request(NO_ROW_SYSTEM, BODY);
    refused(test, &put);
    for (uint8_t source = 0; source < 8; source += 3) {
        put = request(INK, BODY);
        put.source = source;
        refused(test, &put);
    }
    for (uint32_t index = 0; index < sizeof put.reserved; index++) {
        put = request(INK, BODY);
        put.reserved[index] = 1;
        refused(test, &put);
    }
    put = request(INK, BODY);
    put.bytes = NULL;
    refused(test, &put);
    CHECK(test, !blobs_put(NULL, &put, body));
    CHECK(test, !blobs_put(&fx_store, NULL, body));
    CHECK(test, !blobs_put(&fx_store, &put, NULL));
    CHECK_EQ_U64(test, fx_count_files().finals, 0);
    CHECK_EQ_U64(test, fx_queued(INK) + fx_queued(PAD), 0);
}

static void t_a_put_answers_into_the_first_row_of_its_system(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put;
    CHECK(test, start());
    put = request(INK, BODY);
    put.source = IO_SOURCE_PARTS;
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[INK].stored, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_stored.source, IO_SOURCE_PARTS);
}

static void t_a_put_while_low_space_is_refused(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put;
    CHECK(test, start());
    put = request(INK, BODY);
    fx_turn(true);
    refused(test, &put);
    CHECK_EQ_U64(test, fx_count_files().finals, 0);
    fx_turn(false);
    CHECK(test, blobs_put(&fx_store, &put, hash));
}

static void t_a_put_below_the_kept_free_space_is_refused(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put;
    uint64_t free_bytes = 0;
    ports_kfs_t files;
    fx_reset();
    files = simfs_port(&fx_blob_fs);
    CHECK_EQ_U64(test, files.ops->free_bytes(files.ctx, &free_bytes), PORTS_KFS_OK);
    fx_keep_free = free_bytes - BODY + 1u;
    CHECK(test, fx_start());
    put = request(INK, BODY);
    refused(test, &put);
    fx_keep_free = free_bytes - BODY;
    CHECK(test, fx_restart());
    CHECK(test, blobs_put(&fx_store, &put, hash));
    fx_keep_free = free_bytes + 1u;
    CHECK(test, fx_restart());
    put.len = BODY - 1u;
    refused(test, &put);
}

static void t_a_damaged_file_under_the_final_name_is_written_again(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    char name[IO_HASH_BYTES * 2 + 1];
    blobs_put_request put;
    CHECK(test, start());
    put = request(INK, BODY);
    fx_hash(body, BODY, hash);
    fx_name_of(hash, name);
    CHECK(test, fx_write_file(name, body, BODY - 1u));
    CHECK(test, blobs_window(&fx_store, hash, &(uint32_t){0}) == NULL);
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK(test, fx_reads_right(hash, body, BODY));
    body[0] ^= 1u;
    CHECK(test, fx_write_file(name, body, BODY));
    body[0] ^= 1u;
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK(test, fx_reads_right(hash, body, BODY));
    CHECK_EQ_U64(test, fx_queued(INK), 2);
}

static void t_a_put_answers_the_subsystem_that_asked(ctest_t *test) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put;
    CHECK(test, start());
    put = request(INK, BODY);
    put.kind = OTHER_STORED;
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK_EQ_U64(test, fx_queued(INK), 1);
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_ledger.answers, 1);
    CHECK_EQ_U64(test, fx_ledger.last_stored.stream, 77);
    CHECK_EQ_U64(test, fx_ledger.last_stored.outcome, IO_STORED_OK);
    CHECK_EQ_MEM(test, fx_ledger.last_stored.hash, IO_HASH_BYTES, hash, IO_HASH_BYTES);
    CHECK_EQ_U64(test, fx_scribe[INK].stored + fx_scribe[INK].failed, 0);
    put.kind = KIND_STORED;
    CHECK(test, blobs_put(&fx_store, &put, hash));
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[INK].stored, 1);
    CHECK_EQ_U64(test, fx_ledger.answers, 1);
    CHECK_EQ_U64(test, fx_bad_answers, 0);
}

static void t_a_put_with_a_kind_of_no_row_is_refused(ctest_t *test) {
    static const uint16_t kinds[] = {KIND_PART, KIND_CLOSE, OTHER_PART, OTHER_CLOSE, KIND_WRITE, 0, UINT16_MAX};
    blobs_put_request put;
    CHECK(test, start());
    for (uint32_t index = 0; index < sizeof kinds / sizeof kinds[0]; index++) {
        put = request(INK, BODY);
        put.kind = kinds[index];
        refused(test, &put);
    }
    put = request(PAD, BODY);
    put.kind = OTHER_STORED;
    refused(test, &put);
    CHECK_EQ_U64(test, fx_count_files().finals, 0);
    CHECK_EQ_U64(test, fx_queued(INK) + fx_queued(PAD), 0);
    put.kind = KIND_STORED;
    CHECK(test, blobs_put(&fx_store, &put, (unsigned char[IO_HASH_BYTES]){0}));
    CHECK_EQ_U64(test, fx_queued(PAD), 1);
}

CTEST_SUITE("blobs_put",
            {"a_put_stores_the_bytes_under_their_hash_and_answers", t_a_put_stores_the_bytes_under_their_hash_and_answers},
            {"the_same_content_stored_again_writes_nothing_and_answers",
             t_the_same_content_stored_again_writes_nothing_and_answers},
            {"the_largest_put_and_one_byte_more", t_the_largest_put_and_one_byte_more},
            {"an_empty_put_stores_the_empty_blob", t_an_empty_put_stores_the_empty_blob},
            {"a_put_with_a_field_out_of_range_is_refused", t_a_put_with_a_field_out_of_range_is_refused},
            {"a_put_answers_into_the_first_row_of_its_system", t_a_put_answers_into_the_first_row_of_its_system},
            {"a_put_while_low_space_is_refused", t_a_put_while_low_space_is_refused},
            {"a_put_below_the_kept_free_space_is_refused", t_a_put_below_the_kept_free_space_is_refused},
            {"a_damaged_file_under_the_final_name_is_written_again",
             t_a_damaged_file_under_the_final_name_is_written_again},
            {"a_put_answers_the_subsystem_that_asked", t_a_put_answers_the_subsystem_that_asked},
            {"a_put_with_a_kind_of_no_row_is_refused", t_a_put_with_a_kind_of_no_row_is_refused})
