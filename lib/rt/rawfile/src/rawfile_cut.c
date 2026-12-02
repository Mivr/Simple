#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static const char rawfile_cut_suffix[] = ".cut";
static const unsigned char rawfile_cut_magic[RAWFILE_MAGIC_BYTES] = {'r', 'a', 'w', 'c', 'u', 't', '0', '1'};

enum {
    RAWFILE_CUT_SUFFIX_BYTES = sizeof rawfile_cut_suffix - 1,
    RAWFILE_CUT_CRC_AT = 8,
    RAWFILE_CUT_ZERO_AT = 12,
    RAWFILE_CUT_OFFSET_AT = 16,
    RAWFILE_CUT_LENGTH_AT = 24,
    RAWFILE_CUT_SIZE_AT = 32,
    RAWFILE_CUT_HEADER_CRC_AT = 40,
    RAWFILE_CUT_GROUP_MAX_AT = 44,
    RAWFILE_CUT_PAIR_BYTES = 8
};

static core_str_t side_name(core_str_t name, char *into) {
    core_str_t side;
    memcpy(into, name.ptr, name.len);
    memcpy(into + name.len, rawfile_cut_suffix, RAWFILE_CUT_SUFFIX_BYTES);
    side.ptr = into;
    side.len = name.len + RAWFILE_CUT_SUFFIX_BYTES;
    return side;
}

static uint64_t side_limit(uint32_t group_max) {
    return (uint64_t)RAWFILE_CUT_LIMIT_GROUPS * ((uint64_t)group_max + RAWFILE_CUT_HEAD_BYTES + RAWFILE_COMMIT_BYTES);
}

static bool side_has_room(const rawfile_walk_state *walk, core_str_t side, uint64_t length, uint64_t *size) {
    const ports_kfs_t *files = &walk->args->files;
    uint64_t limit = side_limit(walk->file->group_max);
    size_t bytes = 0;
    ports_kfs_err_t err = files->ops->read_all(files->ctx, side, NULL, 0, &bytes);
    if (err != PORTS_KFS_OK && err != PORTS_KFS_E_TOO_BIG && err != PORTS_KFS_E_NOT_FOUND) return false;
    if (err == PORTS_KFS_E_NOT_FOUND) bytes = 0;
    *size = bytes;
    return *size <= limit && RAWFILE_CUT_HEAD_BYTES + length <= limit - *size;
}

static void put_head(unsigned char *head, const rawfile_walk_state *walk, const unsigned char *tail, uint64_t length) {
    unsigned char pair[RAWFILE_CUT_PAIR_BYTES];
    memcpy(head, rawfile_cut_magic, RAWFILE_MAGIC_BYTES);
    rawfile_store32(head + RAWFILE_CUT_ZERO_AT, 0);
    rawfile_store64(head + RAWFILE_CUT_OFFSET_AT, walk->start);
    rawfile_store64(head + RAWFILE_CUT_LENGTH_AT, length);
    rawfile_store64(head + RAWFILE_CUT_SIZE_AT, walk->start + length);
    rawfile_store32(head + RAWFILE_CUT_HEADER_CRC_AT, walk->header_crc);
    rawfile_store32(head + RAWFILE_CUT_GROUP_MAX_AT, walk->file->group_max);
    rawfile_store32(pair, rawfile_crc32c(head + RAWFILE_CUT_ZERO_AT, RAWFILE_CUT_HEAD_BYTES - RAWFILE_CUT_ZERO_AT));
    rawfile_store32(pair + 4, rawfile_crc32c(tail, (size_t)length));
    rawfile_store32(head + RAWFILE_CUT_CRC_AT, rawfile_crc32c(pair, sizeof pair));
}

static bool save_cut(const rawfile_walk_state *walk, core_str_t side, const unsigned char *tail, uint64_t length) {
    const ports_kfs_t *files = &walk->args->files;
    unsigned char head[RAWFILE_CUT_HEAD_BYTES];
    put_head(head, walk, tail, length);
    if (files->ops->append_sync(files->ctx, side, head, sizeof head) != PORTS_KFS_OK) return false;
    return files->ops->append_sync(files->ctx, side, tail, (size_t)length) == PORTS_KFS_OK;
}

rawfile_rc rawfile_cut(const rawfile_walk_state *walk, const unsigned char *tail, uint64_t length) {
    const rawfile_open_args *args = walk->args;
    char name[RAWFILE_MARK_NAME_BYTES];
    core_str_t side = side_name(args->name, name);
    uint64_t saved_at = 0;
    ports_kfs_err_t err;
    if (!side_has_room(walk, side, length, &saved_at)) return RAWFILE_UNSAVED;
    if (!save_cut(walk, side, tail, length)) return RAWFILE_UNSAVED;
    walk->opened->saved = true;
    walk->opened->saved_at = saved_at;
    err = args->files.ops->truncate(args->files.ctx, args->name, walk->start);
    if (err == PORTS_KFS_OK) return RAWFILE_OK;
    args->guard->poisoned = true;
    rawfile_mark_write(args->files, args->name, walk->start);
    return rawfile_rc_of(err);
}
