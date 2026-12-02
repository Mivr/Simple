#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static bool name_fits(core_str_t name) {
    return name.ptr != NULL && name.len > 0 && name.len <= RAWFILE_MAX_NAME_BYTES;
}

static rawfile_rc open_checks(const rawfile_open_args *args) {
    if (args->guard->poisoned) return RAWFILE_POISONED;
    if (args->files.ops == NULL || args->visit == NULL || !rawfile_aligned(args->buffer)) return RAWFILE_ARG;
    if (!name_fits(args->name)) return RAWFILE_ARG;
    if (args->buffer_bytes < (uint64_t)RAWFILE_MIN_GROUP_BYTES + RAWFILE_COMMIT_BYTES) return RAWFILE_ARG;
    if (args->import && args->read_only) return RAWFILE_ARG;
    return RAWFILE_OK;
}

static rawfile_rc probe_size(const rawfile_open_args *args, uint64_t *size, bool *found) {
    size_t bytes = 0;
    ports_kfs_err_t err = args->files.ops->read_all(args->files.ctx, args->name, NULL, 0, &bytes);
    *found = err != PORTS_KFS_E_NOT_FOUND;
    if (!*found) return RAWFILE_OK;
    if (err != PORTS_KFS_OK && err != PORTS_KFS_E_TOO_BIG) return rawfile_rc_of(err);
    *size = bytes;
    return RAWFILE_OK;
}

static rawfile_rc find_or_create(const rawfile_open_args *args, rawfile_opened *opened, uint64_t *size) {
    bool found = false;
    rawfile_rc result = probe_size(args, size, &found);
    if (result != RAWFILE_OK) return result;
    if (found) return args->import ? RAWFILE_ARG : RAWFILE_OK;
    if (args->read_only) return RAWFILE_MISSING;
    result = rawfile_create(args, size);
    opened->created = result == RAWFILE_OK;
    return result;
}

static rawfile_rc read_header(rawfile_walk_state *walk, uint32_t *group_max, uint64_t *value) {
    const rawfile_open_args *args = walk->args;
    size_t got = 0;
    ports_kfs_err_t err;
    if (walk->size < RAWFILE_HEADER_BYTES) return RAWFILE_CORRUPT;
    err = args->files.ops->read_at(args->files.ctx, args->name, 0, args->buffer, RAWFILE_HEADER_BYTES, &got);
    if (err != PORTS_KFS_OK) return rawfile_rc_of(err);
    if (got != RAWFILE_HEADER_BYTES) return RAWFILE_IO;
    if (!rawfile_header_check(args->buffer, group_max, value)) return RAWFILE_CORRUPT;
    if (args->buffer_bytes < (uint64_t)*group_max + RAWFILE_COMMIT_BYTES) return RAWFILE_ARG;
    walk->header_crc = rawfile_crc32c(args->buffer, RAWFILE_HEADER_BYTES);
    return RAWFILE_OK;
}

static void start_walk(rawfile_walk_state *walk, uint32_t group_max, uint64_t value) {
    rawfile *file = walk->file;
    file->files = walk->args->files;
    file->name = walk->args->name;
    file->guard = walk->args->guard;
    file->value = value;
    file->synced_end = RAWFILE_HEADER_BYTES;
    file->next_group = 1;
    file->group_max = group_max;
    file->read_only = true;
    file->open = true;
    walk->start = RAWFILE_HEADER_BYTES;
    walk->number = 0;
    walk->window_at = RAWFILE_HEADER_BYTES;
    walk->window_bytes = 0;
}

static rawfile_rc open_file(rawfile *file, const rawfile_open_args *args, rawfile_opened *opened) {
    rawfile_walk_state walk = {file, args, opened, 0, 0, 0, 0, 0, 0};
    uint32_t group_max = 0;
    uint64_t value = 0;
    rawfile_rc result = find_or_create(args, opened, &walk.size);
    if (result == RAWFILE_OK) result = read_header(&walk, &group_max, &value);
    if (result != RAWFILE_OK) return result;
    start_walk(&walk, group_max, value);
    result = rawfile_walk(&walk);
    file->synced_end = walk.start;
    file->next_group = walk.number + 1;
    file->read_only = args->read_only;
    return result;
}

rawfile_rc rawfile_open(rawfile *file, const rawfile_open_args *args, rawfile_opened *opened) {
    rawfile_rc result;
    if (file == NULL) return RAWFILE_ARG;
    memset(file, 0, sizeof *file);
    if (args == NULL || opened == NULL || args->guard == NULL) return RAWFILE_ARG;
    memset(opened, 0, sizeof *opened);
    result = open_checks(args);
    if (result == RAWFILE_OK) result = rawfile_mark_probe(args, opened);
    if (result == RAWFILE_OK) result = open_file(file, args, opened);
    file->open = result == RAWFILE_OK;
    return result;
}

void rawfile_close(rawfile *file) {
    if (file != NULL) file->open = false;
}

bool rawfile_is_open(const rawfile *file) {
    return file != NULL && file->open;
}

uint64_t rawfile_synced_end(const rawfile *file) {
    return file == NULL ? 0 : file->synced_end;
}

uint32_t rawfile_group_max(const rawfile *file) {
    return file == NULL ? 0 : file->group_max;
}
