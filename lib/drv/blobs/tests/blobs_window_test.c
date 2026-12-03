#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"
#include "lib/drv/blobs/tests/reader.h"
#include "lib/rt/evtest/evtest.h"

enum { SMALL = READER_BLOB_BYTES, SEED = READER_SEED, NAME_ROOM = 65, SAMPLE = READER_SAMPLE };

_Static_assert(BLOBS_WINDOWS >= EVSTEP_BLOB_WINDOWS, "the driver keeps every window the engine lets a handler hold");

static unsigned char content[BLOBS_BYTES_MAX + 2];
static unsigned char changed[BLOBS_BYTES_MAX + 2];
static unsigned char hash[IO_HASH_BYTES];
static char name[NAME_ROOM];

static bool start_with_blob(uint32_t len) {
    blobs_put_request put = {.system = INK, .kind = KIND_STORED, .source = IO_SOURCE_DRIVER, .bytes = content,
                             .len = len};
    fx_reset();
    fx_content(SEED, 0, len, content);
    fx_hash(content, len, hash);
    fx_name_of(hash, name);
    if (!fx_start()) return false;
    return blobs_put(&fx_store, &put, hash);
}

static bool reads_absent(void) {
    uint32_t bytes = 7;
    const unsigned char *window = blobs_window(&fx_store, hash, &bytes);
    return window == NULL && bytes == 0;
}

static void t_a_stored_blob_reads_back_with_its_length(ctest_t *test) {
    uint64_t steps;
    CHECK(test, start_with_blob(SMALL));
    steps = simfs_steps(&fx_blob_fs);
    CHECK(test, fx_reads_right(hash, content, SMALL));
    CHECK(test, fx_reads_right(hash, content, SMALL));
    CHECK_EQ_U64(test, simfs_steps(&fx_blob_fs), steps);
}

static void t_a_file_with_one_changed_byte_reads_as_absent(ctest_t *test) {
    uint32_t absent = 0;
    CHECK(test, start_with_blob(SMALL));
    for (uint32_t index = 0; index < SMALL; index++) {
        memcpy(changed, content, SMALL);
        changed[index] ^= (unsigned char)(1u << (index % 8));
        CHECK(test, fx_write_file(name, changed, SMALL));
        absent += reads_absent() ? 1u : 0u;
    }
    CHECK_EQ_U64(test, absent, SMALL);
    CHECK(test, fx_write_file(name, content, SMALL));
    CHECK(test, fx_reads_right(hash, content, SMALL));
}

static void t_a_truncated_or_empty_file_reads_as_absent(ctest_t *test) {
    uint32_t absent = 0;
    CHECK(test, start_with_blob(SMALL));
    for (uint32_t len = 0; len < SMALL; len++) {
        CHECK(test, fx_write_file(name, content, len));
        absent += reads_absent() ? 1u : 0u;
    }
    CHECK_EQ_U64(test, absent, SMALL);
}

static void t_a_longer_file_reads_as_absent(ctest_t *test) {
    CHECK(test, start_with_blob(SMALL));
    memcpy(changed, content, SMALL);
    changed[SMALL] = 0;
    CHECK(test, fx_write_file(name, changed, SMALL + 1));
    CHECK(test, reads_absent());
    CHECK(test, start_with_blob(BLOBS_BYTES_MAX));
    CHECK(test, fx_reads_right(hash, content, BLOBS_BYTES_MAX));
    CHECK(test, fx_write_file(name, content, BLOBS_BYTES_MAX + 1));
    CHECK(test, reads_absent());
}

static void t_a_missing_file_reads_as_absent(ctest_t *test) {
    ports_kfs_t files;
    CHECK(test, start_with_blob(SMALL));
    files = simfs_port(&fx_blob_fs);
    CHECK_EQ_U64(test, files.ops->remove(files.ctx, (core_str_t){.ptr = name, .len = 64}), PORTS_KFS_OK);
    CHECK(test, reads_absent());
    hash[0] ^= 1u;
    CHECK(test, reads_absent());
}

static void t_a_read_the_directory_cannot_answer_reads_as_absent(ctest_t *test) {
    CHECK(test, start_with_blob(SMALL));
    fx_fault(SIMFS_FAULT_DIE, 1);
    CHECK(test, !fx_write_file("zzz", content, 1));
    CHECK(test, reads_absent());
    CHECK(test, simfs_revive(&fx_blob_fs));
    CHECK(test, fx_reads_right(hash, content, SMALL));
}

static void t_the_empty_blob_reads_as_present_with_length_zero(ctest_t *test) {
    uint32_t bytes = 7;
    CHECK(test, start_with_blob(0));
    CHECK(test, blobs_window(&fx_store, hash, &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, fx_write_file(name, content, 1));
    CHECK(test, reads_absent());
}

static void t_missing_arguments_read_as_absent(ctest_t *test) {
    uint32_t bytes = 7;
    CHECK(test, start_with_blob(SMALL));
    CHECK(test, blobs_window(&fx_store, NULL, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, blobs_window(&fx_store, hash, NULL) == NULL);
    bytes = 7;
    CHECK(test, blobs_window(NULL, hash, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
}

static void t_a_window_stays_valid_through_the_next_read(ctest_t *test) {
    unsigned char other_hash[IO_HASH_BYTES];
    blobs_put_request put = {.system = INK, .kind = KIND_STORED, .source = IO_SOURCE_DRIVER, .bytes = changed,
                             .len = SMALL};
    uint32_t first_bytes = 0;
    uint32_t second_bytes = 0;
    const unsigned char *first;
    const unsigned char *second;
    CHECK(test, start_with_blob(SMALL));
    fx_content(SEED + 1, 0, SMALL, changed);
    CHECK(test, blobs_put(&fx_store, &put, other_hash));
    first = blobs_window(&fx_store, hash, &first_bytes);
    second = blobs_window(&fx_store, other_hash, &second_bytes);
    CHECK(test, first != NULL && second != NULL && first != second);
    CHECK_EQ_MEM(test, first, first_bytes, content, SMALL);
    CHECK_EQ_MEM(test, second, second_bytes, changed, SMALL);
    CHECK(test, blobs_window(&fx_store, other_hash, &second_bytes) == first);
}

static void t_a_handler_reads_the_blob_its_event_names_through_the_host(ctest_t *test) {
    uint64_t sum = 0;
    fx_reset();
    CHECK(test, fx_start());
    CHECK(test, fx_push_write(PAD, 41, SEED, FIXTURE_WRITE_PARTS));
    CHECK(test, fx_run());
    fx_content(SEED, 0, FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES, content);
    for (uint32_t index = 0; index < FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES; index++) sum += content[index];
    CHECK_EQ_U64(test, fx_scribe[PAD].seen, 1);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_seen.found, 1);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_seen.bytes, FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES);
    CHECK_EQ_U64(test, fx_scribe[PAD].last_seen.sum, sum);
    CHECK_EQ_U64(test, fx_scribe[PAD].answered, 1);
    CHECK_EQ_U64(test, fx_outlets.delivered, FIXTURE_WRITE_PARTS + 1);
}

static void t_a_third_window_reads_nothing_not_wrong_bytes(ctest_t *test) {
    const reader_book *kept;
    CHECK(test, reader_open());
    CHECK(test, reader_put_three());
    CHECK(test, reader_ask(3));
    CHECK_EQ_U64(test, reader_window_calls, 2);
    kept = reader_kept_book();
    CHECK(test, kept != NULL);
    if (kept == NULL) return;
    CHECK_EQ_U64(test, kept->refused, 1);
    CHECK_EQ_U64(test, kept->reason, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, kept->seen, 0);
    CHECK_EQ_U64(test, reader_seen.records, 0);
    CHECK_EQ_U64(test, reader_seen.hits, 0);
    CHECK(test, reader_ask(2));
    CHECK_EQ_U64(test, reader_window_calls, 4);
    CHECK_EQ_U64(test, reader_seen.records, 2);
    CHECK_EQ_U64(test, reader_seen.hits, 0);
    CHECK_EQ_MEM(test, reader_seen.samples[0], SAMPLE, reader_contents[0], SAMPLE);
    CHECK_EQ_MEM(test, reader_seen.samples[1], SAMPLE, reader_contents[1], SAMPLE);
}

static void t_the_window_is_installed_without_an_adapter(ctest_t *test) {
    evhost_blob_fn window = blobs_window;
    uint32_t bytes = 0;
    fx_reset();
    CHECK(test, fx_start());
    CHECK(test, fx_host.blobs == window);
    CHECK(test, fx_host.blob_context == (void *)&fx_store);
    CHECK(test, fx_push_write(INK, 3, SEED, FIXTURE_WRITE_PARTS));
    CHECK(test, fx_run());
    CHECK_EQ_U64(test, fx_scribe[INK].seen, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.found, 1);
    CHECK_EQ_U64(test, fx_scribe[INK].last_seen.bytes, FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES);
    CHECK(test, window(&fx_store, fx_scribe[INK].last_stored.hash, &bytes) != NULL);
    CHECK_EQ_U64(test, bytes, FIXTURE_WRITE_PARTS * FIXTURE_PART_BYTES);
}

static void t_a_handler_reads_two_windows_and_both_stay_right(ctest_t *test) {
    const reader_book *kept;
    CHECK(test, reader_open());
    CHECK(test, reader_put_three());
    CHECK(test, reader_ask(2));
    CHECK_EQ_U64(test, reader_window_calls, 2);
    kept = reader_kept_book();
    CHECK(test, kept != NULL);
    if (kept == NULL) return;
    CHECK_EQ_U64(test, kept->refused, 0);
    CHECK_EQ_U64(test, kept->seen, 2);
    CHECK_EQ_U64(test, reader_seen.records, 2);
    CHECK_EQ_MEM(test, reader_seen.samples[0], SAMPLE, reader_contents[0], SAMPLE);
    CHECK_EQ_MEM(test, reader_seen.samples[1], SAMPLE, reader_contents[1], SAMPLE);
    CHECK(test, memcmp(reader_contents[0], reader_contents[1], SAMPLE) != 0);
}

static void t_a_third_window_refuses_the_step(ctest_t *test) {
    const reader_book *kept;
    CHECK(test, reader_open());
    CHECK(test, reader_put_three());
    CHECK(test, reader_ask(3));
    CHECK_EQ_U64(test, reader_window_calls, EVSTEP_BLOB_WINDOWS);
    CHECK(test, reader_window_calls <= BLOBS_WINDOWS);
    kept = reader_kept_book();
    CHECK(test, kept != NULL);
    if (kept == NULL) return;
    CHECK_EQ_U64(test, kept->refused, 1);
    CHECK_EQ_U64(test, kept->reason, EV_REFUSED_BLOB_WINDOWS);
    CHECK_EQ_U64(test, kept->kind, READER_ASK);
    CHECK_EQ_U64(test, kept->emit_kind, EV_NO_KIND);
    CHECK_EQ_U64(test, kept->seen, 0);
    CHECK_EQ_U64(test, reader_seen.records, 0);
}

CTEST_SUITE("blobs_window",
            {"a_stored_blob_reads_back_with_its_length", t_a_stored_blob_reads_back_with_its_length},
            {"a_file_with_one_changed_byte_reads_as_absent", t_a_file_with_one_changed_byte_reads_as_absent},
            {"a_truncated_or_empty_file_reads_as_absent", t_a_truncated_or_empty_file_reads_as_absent},
            {"a_longer_file_reads_as_absent", t_a_longer_file_reads_as_absent},
            {"a_missing_file_reads_as_absent", t_a_missing_file_reads_as_absent},
            {"a_read_the_directory_cannot_answer_reads_as_absent", t_a_read_the_directory_cannot_answer_reads_as_absent},
            {"the_empty_blob_reads_as_present_with_length_zero", t_the_empty_blob_reads_as_present_with_length_zero},
            {"missing_arguments_read_as_absent", t_missing_arguments_read_as_absent},
            {"a_window_stays_valid_through_the_next_read", t_a_window_stays_valid_through_the_next_read},
            {"a_handler_reads_the_blob_its_event_names_through_the_host",
             t_a_handler_reads_the_blob_its_event_names_through_the_host},
            {"a_third_window_reads_nothing_not_wrong_bytes", t_a_third_window_reads_nothing_not_wrong_bytes},
            {"the_window_is_installed_without_an_adapter", t_the_window_is_installed_without_an_adapter},
            {"a_handler_reads_two_windows_and_both_stay_right", t_a_handler_reads_two_windows_and_both_stay_right},
            {"a_third_window_refuses_the_step", t_a_third_window_refuses_the_step})
