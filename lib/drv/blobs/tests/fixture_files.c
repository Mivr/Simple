#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/tests/fixture.h"
#include "mbedtls/sha256.h"

enum {
    BLOB_FILES = 64,
    BLOB_DATA_BYTES = 6 * 1024 * 1024,
    BLOB_STORAGE_BYTES = BLOB_DATA_BYTES + 64 * 1024,
    NAME_BYTES = 64,
    PART_NAME_BYTES = 26,
    CENSUS_PAGE = 8
};

simfs_t fx_blob_fs;
fx_moment fx_staging_removed;
uint32_t fx_bad_names;

static _Alignas(16) unsigned char blob_storage[BLOB_STORAGE_BYTES];
static _Alignas(16) unsigned char saved_storage[BLOB_STORAGE_BYTES];
static simfs_t saved_files;
static fx_moment saved_moment;
static uint32_t saved_bad_names;
static size_t saved_bytes;
static ports_kfs_ops_t watched_ops;
static unsigned char read_back[BLOBS_BYTES_MAX + 1];
static const char HEX_DIGITS[] = "0123456789abcdef";

static bool hex_run(const char *text, uint32_t len) {
    for (uint32_t index = 0; index < len; index++) {
        if (strchr(HEX_DIGITS, text[index]) == NULL || text[index] == '\0') return false;
    }
    return true;
}

static bool final_form(core_str_t name) {
    return name.len == NAME_BYTES && hex_run(name.ptr, NAME_BYTES);
}

static bool part_form(core_str_t name) {
    if (name.len != PART_NAME_BYTES || memcmp(name.ptr, "part-", 5) != 0 || name.ptr[9] != '-') return false;
    return hex_run(name.ptr + 5, 4) && hex_run(name.ptr + 10, 16);
}

static void watch(core_str_t name) {
    if (!final_form(name) && !part_form(name)) fx_bad_names++;
}

static uint32_t queued_total(void) {
    if (!evhost_is_open(&fx_host)) return 0;
    return fx_queued(INK) + fx_queued(PAD);
}

static ports_kfs_err_t watched_remove(void *context, core_str_t name) {
    ports_kfs_t inner = simfs_port(&fx_blob_fs);
    watch(name);
    if (part_form(name)) {
        fx_staging_removed = (fx_moment){.steps = simfs_steps(&fx_blob_fs), .fsyncs = simfs_fsyncs(&fx_blob_fs),
                                         .queued = queued_total(), .removals = fx_staging_removed.removals + 1u};
    }
    return inner.ops->remove(context, name);
}

static ports_kfs_err_t watched_append(void *context, core_str_t name, const void *bytes, size_t count) {
    ports_kfs_t inner = simfs_port(&fx_blob_fs);
    watch(name);
    return inner.ops->append_sync(context, name, bytes, count);
}

static ports_kfs_err_t watched_truncate(void *context, core_str_t name, uint64_t size) {
    ports_kfs_t inner = simfs_port(&fx_blob_fs);
    watch(name);
    return inner.ops->truncate(context, name, size);
}

void fx_files_reset(void) {
    (void)simfs_init(&fx_blob_fs, blob_storage, sizeof blob_storage, BLOB_FILES, BLOB_DATA_BYTES);
    watched_ops = *simfs_port(&fx_blob_fs).ops;
    watched_ops.remove = watched_remove;
    watched_ops.append_sync = watched_append;
    watched_ops.truncate = watched_truncate;
    memset(&fx_staging_removed, 0, sizeof fx_staging_removed);
    fx_bad_names = 0;
}

size_t fx_used_storage(simfs_t *files, uint32_t count, uint64_t cap) {
    ports_kfs_t port = simfs_port(files);
    uint64_t free_bytes = cap;
    (void)port.ops->free_bytes(port.ctx, &free_bytes);
    return simfs_storage_bytes(count, 0) + (size_t)(cap - free_bytes);
}

void fx_files_save(void) {
    saved_bytes = fx_used_storage(&fx_blob_fs, BLOB_FILES, BLOB_DATA_BYTES);
    memcpy(saved_storage, blob_storage, saved_bytes);
    saved_files = fx_blob_fs;
    saved_moment = fx_staging_removed;
    saved_bad_names = fx_bad_names;
}

void fx_files_restore(void) {
    memcpy(blob_storage, saved_storage, saved_bytes);
    fx_blob_fs = saved_files;
    fx_staging_removed = saved_moment;
    fx_bad_names = saved_bad_names;
}

bool fx_files_same(void) {
    if (fx_used_storage(&fx_blob_fs, BLOB_FILES, BLOB_DATA_BYTES) != saved_bytes) return false;
    if (memcmp(blob_storage, saved_storage, saved_bytes) != 0) return false;
    if (memcmp(&fx_blob_fs, &saved_files, sizeof saved_files) != 0) return false;
    return memcmp(&fx_staging_removed, &saved_moment, sizeof saved_moment) == 0 && fx_bad_names == saved_bad_names;
}

ports_kfs_t fx_blob_port(void) {
    return (ports_kfs_t){.ops = &watched_ops, .ctx = &fx_blob_fs};
}

void fx_content(uint64_t stream, uint64_t offset, uint32_t len, unsigned char *into) {
    for (uint32_t index = 0; index < len; index++) into[index] = (unsigned char)(stream * 31u + (offset + index) * 7u + 1u);
}

void fx_hash(const unsigned char *bytes, uint32_t len, unsigned char *hash) {
    static const unsigned char nothing[1] = {0};
    (void)mbedtls_sha256(len == 0 ? nothing : bytes, len, hash, 0);
}

void fx_stream_hash(uint64_t stream, uint32_t total, unsigned char *hash) {
    fx_content(stream, 0, total, read_back);
    fx_hash(read_back, total, hash);
}

void fx_name_of(const unsigned char *hash, char *name) {
    for (uint32_t index = 0; index < IO_HASH_BYTES; index++) {
        name[2 * index] = HEX_DIGITS[hash[index] >> 4];
        name[2 * index + 1] = HEX_DIGITS[hash[index] & 15u];
    }
    name[NAME_BYTES] = '\0';
}

static core_str_t text_of(const char *name) {
    return (core_str_t){.ptr = name, .len = strlen(name)};
}

bool fx_file_exists(const char *name) {
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    size_t size = 0;
    ports_kfs_err_t probe = files.ops->read_all(files.ctx, text_of(name), NULL, 0, &size);
    return probe == PORTS_KFS_OK || probe == PORTS_KFS_E_TOO_BIG;
}

bool fx_write_file(const char *name, const unsigned char *bytes, uint32_t len) {
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    return files.ops->replace(files.ctx, text_of(name), bytes, len, BLOBS_FILE_MODE) == PORTS_KFS_OK;
}

bool fx_file_is(const unsigned char *hash, const unsigned char *bytes, uint32_t len) {
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    char name[NAME_BYTES + 1];
    size_t got = 0;
    fx_name_of(hash, name);
    if (files.ops->read_all(files.ctx, text_of(name), read_back, sizeof read_back, &got) != PORTS_KFS_OK) return false;
    return got == len && memcmp(read_back, bytes, len) == 0;
}

static bool final_sound(const ports_kfs_dirent_t *entry) {
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    unsigned char hash[IO_HASH_BYTES];
    char name[NAME_BYTES + 1];
    size_t got = 0;
    core_str_t key = {.ptr = entry->name, .len = entry->name_len};
    if (files.ops->read_all(files.ctx, key, read_back, sizeof read_back, &got) != PORTS_KFS_OK) return false;
    fx_hash(read_back, (uint32_t)got, hash);
    fx_name_of(hash, name);
    return memcmp(name, entry->name, NAME_BYTES) == 0;
}

static void census_entry(fx_census *census, const ports_kfs_dirent_t *entry) {
    core_str_t key = {.ptr = entry->name, .len = entry->name_len};
    if (part_form(key)) {
        census->stagings++;
        return;
    }
    if (final_form(key) && final_sound(entry)) {
        census->finals++;
        return;
    }
    census->unsound++;
}

fx_census fx_count_files(void) {
    static ports_kfs_dirent_t page[CENSUS_PAGE];
    ports_kfs_t files = simfs_port(&fx_blob_fs);
    fx_census census = {0, 0, 0};
    char after[NAME_BYTES + 1] = {0};
    bool more = true;
    while (more) {
        uint32_t count = 0;
        if (files.ops->list(files.ctx, text_of(after), page, CENSUS_PAGE, &count, &more) != PORTS_KFS_OK) {
            census.unsound++;
            return census;
        }
        for (uint32_t index = 0; index < count; index++) census_entry(&census, &page[index]);
        if (count > 0) memcpy(after, page[count - 1u].name, (size_t)page[count - 1u].name_len + 1u);
    }
    return census;
}

bool fx_reads_right(const unsigned char *hash, const unsigned char *bytes, uint32_t len) {
    uint32_t got = 0;
    const unsigned char *window = blobs_window(&fx_store, hash, &got);
    return window != NULL && got == len && memcmp(window, bytes, len) == 0;
}

void fx_fault(simfs_fault_kind_t kind, uint64_t arg) {
    (void)simfs_fault(&fx_blob_fs, &(simfs_fault_t){kind, arg});
}
