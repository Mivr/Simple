#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

bool rawfile_cursor_init(rawfile_cursor *cursor, unsigned char *window, uint32_t window_cap, uint64_t offset) {
    if (cursor == NULL || !rawfile_aligned(window) || window_cap < RAWFILE_MIN_WINDOW_BYTES) return false;
    cursor->window = window;
    cursor->window_cap = window_cap;
    cursor->window_bytes = 0;
    cursor->window_at = offset;
    cursor->offset = offset;
    return true;
}

static bool window_holds(const rawfile_cursor *cursor, uint64_t count) {
    if (cursor->offset < cursor->window_at) return false;
    return cursor->offset + count <= cursor->window_at + cursor->window_bytes;
}

static bool size_fits(const rawfile *file, const rawfile_cursor *cursor, uint32_t size) {
    if (size < RAWFILE_FRAME_BYTES || size % RAWFILE_ALIGN != 0 || size > RAWFILE_MAX_RECORD_BYTES) return false;
    return cursor->offset + size <= file->synced_end;
}

static rawfile_rc read_into(const rawfile *file, uint64_t from, unsigned char *into, uint32_t count) {
    size_t got = 0;
    ports_kfs_err_t err = file->files.ops->read_at(file->files.ctx, file->name, from, into, count, &got);
    if (err != PORTS_KFS_OK) return rawfile_rc_of(err);
    return got == count ? RAWFILE_OK : RAWFILE_IO;
}

static rawfile_rc top_up(const rawfile *file, rawfile_cursor *cursor, uint64_t count) {
    uint64_t room;
    uint32_t target;
    rawfile_rc result;
    if (window_holds(cursor, count) || cursor->offset < cursor->window_at) return RAWFILE_OK;
    room = file->synced_end - cursor->window_at;
    target = room < cursor->window_cap ? (uint32_t)room : cursor->window_cap;
    if (cursor->offset + count > cursor->window_at + target || cursor->window_bytes >= target) return RAWFILE_OK;
    result = read_into(file, cursor->window_at + cursor->window_bytes, cursor->window + cursor->window_bytes,
                   target - cursor->window_bytes);
    if (result == RAWFILE_OK) cursor->window_bytes = target;
    return result;
}

static rawfile_rc read_loose(const rawfile *file, rawfile_cursor *cursor, const unsigned char **record_bytes, uint32_t *size) {
    rawfile_rc result;
    cursor->window_bytes = 0;
    result = read_into(file, cursor->offset, cursor->window, RAWFILE_FRAME_BYTES);
    if (result != RAWFILE_OK) return result;
    *size = rawfile_load32(cursor->window + RAWFILE_SIZE_AT);
    if (!size_fits(file, cursor, *size)) return RAWFILE_CORRUPT;
    *record_bytes = cursor->window;
    return read_into(file, cursor->offset + RAWFILE_FRAME_BYTES, cursor->window + RAWFILE_FRAME_BYTES,
                     *size - RAWFILE_FRAME_BYTES);
}

static rawfile_rc load_record(const rawfile *file, rawfile_cursor *cursor, const unsigned char **record_bytes, uint32_t *size) {
    rawfile_rc result = top_up(file, cursor, RAWFILE_FRAME_BYTES);
    if (result != RAWFILE_OK) return result;
    if (!window_holds(cursor, RAWFILE_FRAME_BYTES)) return read_loose(file, cursor, record_bytes, size);
    *record_bytes = cursor->window + (cursor->offset - cursor->window_at);
    *size = rawfile_load32(*record_bytes + RAWFILE_SIZE_AT);
    if (!size_fits(file, cursor, *size)) return RAWFILE_CORRUPT;
    result = top_up(file, cursor, *size);
    if (result != RAWFILE_OK) return result;
    if (!window_holds(cursor, *size)) return read_loose(file, cursor, record_bytes, size);
    *record_bytes = cursor->window + (cursor->offset - cursor->window_at);
    return RAWFILE_OK;
}

static void pass_commit(rawfile_cursor *cursor) {
    uint64_t group_at = cursor->offset + RAWFILE_COMMIT_BYTES;
    uint64_t held_end = cursor->window_at + cursor->window_bytes;
    uint32_t kept = 0;
    if (cursor->window_bytes > 0 && group_at >= cursor->window_at && group_at <= held_end) {
        kept = (uint32_t)(held_end - group_at);
        memmove(cursor->window, cursor->window + (group_at - cursor->window_at), kept);
    }
    cursor->window_at = group_at;
    cursor->window_bytes = kept;
    cursor->offset = group_at;
}

static rawfile_rc next_checks(const rawfile *file, const rawfile_cursor *cursor, const rawfile_record *record) {
    if (file == NULL || cursor == NULL || record == NULL || cursor->window == NULL) return RAWFILE_ARG;
    return file->open ? RAWFILE_OK : RAWFILE_CLOSED;
}

rawfile_rc rawfile_next(const rawfile *file, rawfile_cursor *cursor, rawfile_record *record) {
    const unsigned char *record_bytes = NULL;
    uint32_t size = 0;
    rawfile_rc result = next_checks(file, cursor, record);
    while (result == RAWFILE_OK) {
        if (cursor->offset >= file->synced_end) return RAWFILE_END;
        result = load_record(file, cursor, &record_bytes, &size);
        if (result != RAWFILE_OK) return result;
        if (!rawfile_parse(record_bytes, size, cursor->offset, record)) return RAWFILE_CORRUPT;
        if (record->type != RAWFILE_COMMIT) {
            record->group = cursor->window_at;
            cursor->offset += size;
            return RAWFILE_OK;
        }
        if (rawfile_commit_of(record).file_value != file->value) return RAWFILE_CORRUPT;
        pass_commit(cursor);
    }
    return result;
}
