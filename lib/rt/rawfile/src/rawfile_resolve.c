#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static bool origin_ends_by(const rawfile_record *record, uint64_t limit) {
    uint32_t origin_bytes = rawfile_event_bytes(RAWFILE_EVENT, record->head.len);
    if (origin_bytes == 0 || record->origin.offset > limit) return false;
    return origin_bytes <= limit - record->origin.offset;
}

static rawfile_rc resolve_checks(const rawfile *file, const rawfile_record *record, const unsigned char *window,
                                 uint32_t window_cap) {
    if (file == NULL || record == NULL || record->type != RAWFILE_RECEIVED) return RAWFILE_ARG;
    if (!rawfile_aligned(window) || window_cap < RAWFILE_ORIGIN_WINDOW_BYTES) return RAWFILE_ARG;
    return file->open ? RAWFILE_OK : RAWFILE_CLOSED;
}

static bool origin_placed(const rawfile *file, const rawfile_record *record) {
    uint64_t limit = record->offset < file->synced_end ? record->offset : file->synced_end;
    if (record->origin.offset < RAWFILE_HEADER_BYTES || record->origin.offset % RAWFILE_ALIGN != 0) return false;
    return origin_ends_by(record, limit);
}

static rawfile_rc read_origin(const rawfile *file, uint64_t offset, unsigned char *window, uint32_t origin_bytes) {
    size_t got = 0;
    ports_kfs_err_t err = file->files.ops->read_at(file->files.ctx, file->name, offset, window, origin_bytes, &got);
    if (err != PORTS_KFS_OK || got != origin_bytes) return RAWFILE_IO;
    return RAWFILE_OK;
}

static bool origin_named(const rawfile_record *origin, const rawfile_record *record) {
    if (origin->type != RAWFILE_EVENT) return false;
    if (origin->system != record->origin.system || origin->head.seq != record->origin.seq) return false;
    return origin->head.len == record->head.len && origin->head.time_us == record->head.time_us;
}

static bool origin_content_same(const rawfile_record *origin, const rawfile_record *record) {
    if (record->payload == NULL) return origin->crc == record->origin.crc;
    return memcmp(record->payload, origin->payload, record->head.len) == 0;
}

rawfile_rc rawfile_resolve(const rawfile *file, rawfile_record *record, unsigned char *window, uint32_t window_cap) {
    rawfile_record origin;
    uint32_t origin_bytes;
    rawfile_rc result = resolve_checks(file, record, window, window_cap);
    if (result != RAWFILE_OK) return result;
    if (!origin_placed(file, record)) return RAWFILE_CORRUPT;
    origin_bytes = rawfile_event_bytes(RAWFILE_EVENT, record->head.len);
    result = read_origin(file, record->origin.offset, window, origin_bytes);
    if (result != RAWFILE_OK) return result;
    if (!rawfile_parse(window, origin_bytes, record->origin.offset, &origin)) return RAWFILE_CORRUPT;
    if (!origin_named(&origin, record) || !origin_content_same(&origin, record)) return RAWFILE_CORRUPT;
    record->payload = origin.payload;
    return RAWFILE_OK;
}
