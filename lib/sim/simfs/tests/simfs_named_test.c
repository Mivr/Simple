#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/sim/simfs/simfs.h"

enum { NAMED_FILES = 4, NAMED_DATA_BYTES = 512, NAMED_STORAGE_BYTES = 4096 };

static _Alignas(16) unsigned char named_storage[NAMED_STORAGE_BYTES];
static simfs_t named_fs;
static simfs_t ported_fs;
static _Alignas(16) unsigned char ported_storage[NAMED_STORAGE_BYTES];

static const unsigned char LETTERS[] = {0x61, 0x62, 0x63, 0x64, 0x65, 0x66};

static bool named_start(void) {
    return simfs_init(&named_fs, named_storage, sizeof named_storage, NAMED_FILES, NAMED_DATA_BYTES) &&
           simfs_init(&ported_fs, ported_storage, sizeof ported_storage, NAMED_FILES, NAMED_DATA_BYTES);
}

static ports_kfs_err_t named_read(simfs_t *files, unsigned char *buffer, size_t *bytes) {
    simfs_read read = {.buffer = buffer, .capacity = sizeof LETTERS, .bytes = bytes};
    return simfs_read_all(files, core_str_from_cstr("letters"), &read);
}

static void t_named_append_and_read_match_the_port(ctest_t *test) {
    ports_kfs_t port = simfs_port(&ported_fs);
    core_str_t name = core_str_from_cstr("letters");
    unsigned char named_bytes[sizeof LETTERS] = {0};
    unsigned char ported_bytes[sizeof LETTERS] = {0};
    size_t named_count = 0;
    size_t ported_count = 0;
    CHECK(test, named_start());
    CHECK_EQ_I64(test, simfs_append_sync(&named_fs, name, LETTERS, sizeof LETTERS), PORTS_KFS_OK);
    CHECK_EQ_I64(test, port.ops->append_sync(port.ctx, name, LETTERS, sizeof LETTERS), PORTS_KFS_OK);
    CHECK_EQ_I64(test, named_read(&named_fs, named_bytes, &named_count), PORTS_KFS_OK);
    CHECK_EQ_I64(test, port.ops->read_all(port.ctx, name, ported_bytes, sizeof ported_bytes, &ported_count), PORTS_KFS_OK);
    CHECK_EQ_U64(test, named_count, 6);
    CHECK_EQ_U64(test, ported_count, 6);
    CHECK_EQ_MEM(test, named_bytes, sizeof named_bytes, LETTERS, sizeof LETTERS);
    CHECK_EQ_U64(test, simfs_steps(&named_fs), simfs_steps(&ported_fs));
    CHECK_EQ_U64(test, simfs_fsyncs(&named_fs), simfs_fsyncs(&ported_fs));
}

static void t_named_truncate_free_and_remove_match_the_port(ctest_t *test) {
    ports_kfs_t port = simfs_port(&ported_fs);
    core_str_t name = core_str_from_cstr("letters");
    uint64_t named_free = 0;
    uint64_t ported_free = 0;
    unsigned char bytes[sizeof LETTERS] = {0};
    size_t count = 0;
    CHECK(test, named_start());
    CHECK_EQ_I64(test, simfs_append_sync(&named_fs, name, LETTERS, sizeof LETTERS), PORTS_KFS_OK);
    CHECK_EQ_I64(test, port.ops->append_sync(port.ctx, name, LETTERS, sizeof LETTERS), PORTS_KFS_OK);
    CHECK_EQ_I64(test, simfs_truncate(&named_fs, name, 2), PORTS_KFS_OK);
    CHECK_EQ_I64(test, port.ops->truncate(port.ctx, name, 2), PORTS_KFS_OK);
    CHECK_EQ_I64(test, named_read(&named_fs, bytes, &count), PORTS_KFS_OK);
    CHECK_EQ_U64(test, count, 2);
    CHECK_EQ_I64(test, simfs_free_bytes(&named_fs, &named_free), PORTS_KFS_OK);
    CHECK_EQ_I64(test, port.ops->free_bytes(port.ctx, &ported_free), PORTS_KFS_OK);
    CHECK_EQ_U64(test, named_free, ported_free);
    CHECK_EQ_U64(test, named_free, 510);
    CHECK_EQ_I64(test, simfs_remove(&named_fs, name), PORTS_KFS_OK);
    CHECK_EQ_I64(test, named_read(&named_fs, bytes, &count), PORTS_KFS_E_NOT_FOUND);
    CHECK_EQ_I64(test, simfs_remove(&named_fs, name), PORTS_KFS_E_NOT_FOUND);
}

static void t_named_read_without_a_read_is_refused(ctest_t *test) {
    CHECK(test, named_start());
    CHECK_EQ_I64(test, simfs_append_sync(&named_fs, core_str_from_cstr("letters"), LETTERS, 1), PORTS_KFS_OK);
    CHECK_EQ_I64(test, simfs_read_all(&named_fs, core_str_from_cstr("letters"), NULL), PORTS_KFS_E_ARG);
}

static void t_named_calls_on_no_files_are_refused(ctest_t *test) {
    uint64_t free_bytes = 0;
    CHECK_EQ_I64(test, simfs_append_sync(NULL, core_str_from_cstr("letters"), LETTERS, 1), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(test, simfs_truncate(NULL, core_str_from_cstr("letters"), 0), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(test, simfs_remove(NULL, core_str_from_cstr("letters")), PORTS_KFS_E_ARG);
    CHECK_EQ_I64(test, simfs_free_bytes(NULL, &free_bytes), PORTS_KFS_E_ARG);
}

CTEST_SUITE("simfs_named", {"named_append_and_read_match_the_port", t_named_append_and_read_match_the_port},
            {"named_truncate_free_and_remove_match_the_port", t_named_truncate_free_and_remove_match_the_port},
            {"named_read_without_a_read_is_refused", t_named_read_without_a_read_is_refused},
            {"named_calls_on_no_files_are_refused", t_named_calls_on_no_files_are_refused})
