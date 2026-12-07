#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/blobs/tests/fixture.h"

enum { MANY_PARTS = 40, MANY_FINALS = 10, NAME_ROOM = 65 };

static unsigned char content[64];

static bool init_with(const blobs_config *config) {
    return blobs_init(&fx_store, config);
}

static void refuse_kinds(ctest_t *test, blobs_kinds second) {
    blobs_config config;
    fx_reset();
    fx_kinds[1] = second;
    fx_kind_count = 2;
    config = blobs_fx_config();
    CHECK(test, !init_with(&config));
}

static void t_a_config_with_bad_rows_is_refused(ctest_t *test) {
    blobs_kinds base = {.system = INK, .part_kind = KIND_PART, .close_kind = KIND_CLOSE, .stored_kind = KIND_STORED};
    blobs_kinds row = {.system = EV_MAX_SYSTEMS, .part_kind = 1, .close_kind = 2, .stored_kind = 3};
    refuse_kinds(test, row);
    refuse_kinds(test, (blobs_kinds){.system = PAD, .part_kind = 1, .close_kind = 1, .stored_kind = 3});
    refuse_kinds(test, (blobs_kinds){.system = PAD, .part_kind = 1, .close_kind = 2, .stored_kind = 1});
    refuse_kinds(test, (blobs_kinds){.system = PAD, .part_kind = 1, .close_kind = 2, .stored_kind = 2});
    refuse_kinds(test, base);
    refuse_kinds(test, (blobs_kinds){.system = INK, .part_kind = KIND_STORED, .close_kind = 2, .stored_kind = 3});
    refuse_kinds(test, (blobs_kinds){.system = INK, .part_kind = 1, .close_kind = KIND_PART, .stored_kind = 3});
    refuse_kinds(test, (blobs_kinds){.system = INK, .part_kind = 1, .close_kind = 2, .stored_kind = KIND_CLOSE});
    fx_reset();
    fx_kinds[1] = (blobs_kinds){.system = PAD, .part_kind = KIND_PART, .close_kind = KIND_CLOSE, .stored_kind = KIND_STORED};
    fx_kind_count = 2;
    CHECK(test, fx_start());
}

static ports_kfs_ops_t without(uint32_t which) {
    ports_kfs_ops_t ops = *fx_blob_port().ops;
    if (which == 0) ops.read_all = NULL;
    if (which == 1) ops.read_at = NULL;
    if (which == 2) ops.truncate = NULL;
    if (which == 3) ops.replace = NULL;
    if (which == 4) ops.append_sync = NULL;
    if (which == 5) ops.list = NULL;
    if (which == 6) ops.remove = NULL;
    if (which == 7) ops.free_bytes = NULL;
    return ops;
}

static void t_a_config_missing_a_part_is_refused(ctest_t *test) {
    blobs_config config;
    ports_kfs_ops_t ops;
    fx_reset();
    CHECK(test, !blobs_init(NULL, &(blobs_config){0}));
    CHECK(test, !init_with(NULL));
    config = blobs_fx_config();
    config.host = NULL;
    CHECK(test, !init_with(&config));
    config = blobs_fx_config();
    config.windows = NULL;
    CHECK(test, !init_with(&config));
    config = blobs_fx_config();
    config.kinds = NULL;
    CHECK(test, !init_with(&config));
    config = blobs_fx_config();
    config.kind_count = 0;
    CHECK(test, !init_with(&config));
    config = blobs_fx_config();
    config.files.ops = NULL;
    CHECK(test, !init_with(&config));
    for (uint32_t which = 0; which < 8; which++) {
        config = blobs_fx_config();
        ops = without(which);
        config.files.ops = &ops;
        CHECK(test, init_with(&config) == (which == 2));
    }
}

static void t_the_most_kind_rows_and_one_more(ctest_t *test) {
    blobs_config config;
    fx_reset();
    for (uint16_t index = 0; index <= BLOBS_KINDS; index++) {
        uint16_t base = (uint16_t)(EV_SCOPE_KINDS + 3u * index);
        fx_kinds[index % BLOBS_KINDS] =
            (blobs_kinds){.system = INK, .part_kind = base, .close_kind = base + 1u, .stored_kind = base + 2u};
    }
    fx_kind_count = BLOBS_KINDS;
    config = blobs_fx_config();
    CHECK(test, init_with(&config));
    config.kind_count = BLOBS_KINDS + 1;
    CHECK(test, !init_with(&config));
}

static void make_file(ctest_t *test, const char *name) {
    fx_content(7, 0, sizeof content, content);
    CHECK(test, fx_write_file(name, content, sizeof content));
}

static void t_staging_files_are_removed_at_start_and_nothing_else(ctest_t *test) {
    static const char *const kept[] = {"other", "parz", "pa", "part", "part!", "zzz"};
    static const char *const removed[] = {"part-", "part-0001-0000000000000007", "part-x", "part-ffff-ffffffffffffffff"};
    unsigned char hash[IO_HASH_BYTES];
    char name[NAME_ROOM];
    fx_reset();
    for (uint32_t index = 0; index < 6; index++) make_file(test, kept[index]);
    for (uint32_t index = 0; index < 4; index++) make_file(test, removed[index]);
    fx_hash(content, sizeof content, hash);
    fx_name_of(hash, name);
    make_file(test, name);
    CHECK(test, fx_start());
    for (uint32_t index = 0; index < 6; index++) CHECK(test, fx_file_exists(kept[index]));
    for (uint32_t index = 0; index < 4; index++) CHECK(test, !fx_file_exists(removed[index]));
    CHECK(test, fx_reads_right(hash, content, sizeof content));
}

static void t_staging_files_across_many_listing_pages_are_removed(ctest_t *test) {
    char name[NAME_ROOM];
    fx_census census;
    fx_reset();
    for (uint32_t index = 0; index < MANY_PARTS; index++) {
        (void)snprintf(name, sizeof name, "part-0002-%016x", index);
        make_file(test, name);
    }
    for (uint32_t index = 0; index < MANY_FINALS; index++) {
        unsigned char hash[IO_HASH_BYTES];
        fx_content(index, 0, sizeof content, content);
        fx_hash(content, sizeof content, hash);
        fx_name_of(hash, name);
        CHECK(test, fx_write_file(name, content, sizeof content));
    }
    CHECK(test, fx_start());
    census = fx_count_files();
    CHECK_EQ_U64(test, census.stagings, 0);
    CHECK_EQ_U64(test, census.finals, MANY_FINALS);
    CHECK_EQ_U64(test, census.unsound, 0);
}

static void check_refuses_everything(ctest_t *test) {
    drv port = fx_port();
    unsigned char hash[IO_HASH_BYTES] = {0};
    uint32_t bytes = 5;
    blobs_put_request put = {.system = INK, .source = IO_SOURCE_DRIVER, .bytes = content, .len = 4};
    evhost_delivery delivery = {.system = INK, .head = {.len = IO_BLOB_CLOSE_BYTES, .kind = KIND_CLOSE}, .payload = content};
    CHECK(test, !port.take(port.self, &delivery));
    CHECK(test, !blobs_put(&fx_store, &put, hash));
    CHECK(test, blobs_window(&fx_store, hash, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    CHECK(test, !port.busy(port.self));
    port.turn(port.self, &(drv_turn){.low_space = true});
}

static void t_a_start_that_cannot_clear_its_staging_files_fails(ctest_t *test) {
    blobs_config config;
    fx_reset();
    make_file(test, "part-0001-0000000000000001");
    fx_fault(SIMFS_FAULT_FSYNC_IO, 1);
    config = blobs_fx_config();
    CHECK(test, !init_with(&config));
    check_refuses_everything(test);
    fx_reset();
    make_file(test, "part-0001-0000000000000001");
    fx_fault(SIMFS_FAULT_DIE, 1);
    CHECK(test, !fx_write_file("zzz", content, 1));
    config = blobs_fx_config();
    CHECK(test, !init_with(&config));
}

static void t_a_store_never_started_refuses_everything(ctest_t *test) {
    drv port = blobs_driver(NULL);
    uint32_t bytes = 5;
    fx_reset();
    check_refuses_everything(test);
    CHECK(test, !port.take(port.self, NULL));
    CHECK_EQ_U64(test, port.idle_ms(port.self), UINT32_MAX);
    CHECK(test, !port.busy(port.self));
    port.turn(port.self, NULL);
    CHECK(test, blobs_window(NULL, content, &bytes) == NULL);
    CHECK_EQ_U64(test, bytes, 0);
    CHECK(test, fx_start());
    port = fx_port();
    CHECK(test, port.take(port.self, &(evhost_delivery){.system = INK, .head = {.kind = KIND_PART}}));
    CHECK(test, !port.take(port.self, NULL));
}

CTEST_SUITE("blobs_init",
            {"a_config_with_bad_rows_is_refused", t_a_config_with_bad_rows_is_refused},
            {"a_config_missing_a_part_is_refused", t_a_config_missing_a_part_is_refused},
            {"the_most_kind_rows_and_one_more", t_the_most_kind_rows_and_one_more},
            {"staging_files_are_removed_at_start_and_nothing_else", t_staging_files_are_removed_at_start_and_nothing_else},
            {"staging_files_across_many_listing_pages_are_removed",
             t_staging_files_across_many_listing_pages_are_removed},
            {"a_start_that_cannot_clear_its_staging_files_fails", t_a_start_that_cannot_clear_its_staging_files_fails},
            {"a_store_never_started_refuses_everything", t_a_store_never_started_refuses_everything})
