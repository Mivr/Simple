#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static const unsigned char *walk_group_bytes(const rawfile_walk_state *walk) {
    return walk->args->buffer + (walk->start - walk->window_at);
}

static rawfile_rc hold_window(rawfile_walk_state *walk, uint32_t want) {
    const rawfile_open_args *args = walk->args;
    uint64_t held_end = walk->window_at + walk->window_bytes;
    uint32_t kept = (uint32_t)(held_end - walk->start);
    size_t got = 0;
    ports_kfs_err_t err;
    if (walk->start + want <= held_end) return RAWFILE_OK;
    memmove(args->buffer, walk_group_bytes(walk), kept);
    walk->window_at = walk->start;
    walk->window_bytes = kept;
    err = args->files.ops->read_at(args->files.ctx, args->name, held_end, args->buffer + kept, want - kept, &got);
    if (err != PORTS_KFS_OK) return rawfile_rc_of(err);
    if (got != (size_t)(want - kept)) return RAWFILE_IO;
    walk->window_bytes = want;
    return RAWFILE_OK;
}

static bool commit_closes(const rawfile_walk_state *walk, const rawfile_record *record, uint32_t position, uint32_t records) {
    rawfile_commit_fields fields = rawfile_commit_of(record);
    return fields.group_bytes == position && fields.records == records && fields.group_number == walk->number + 1 &&
           fields.file_value == walk->file->value;
}

static bool scan_group(const rawfile_walk_state *walk, uint32_t want, uint32_t *position) {
    const unsigned char *group = walk_group_bytes(walk);
    rawfile_record record;
    uint32_t records = 0;
    while (*position < want && rawfile_parse(group + *position, want - *position, walk->start + *position, &record)) {
        if (record.type == RAWFILE_COMMIT) return commit_closes(walk, &record, *position, records);
        records++;
        *position += record.size;
    }
    return false;
}

static rawfile_rc visit_group(rawfile_walk_state *walk, uint32_t group_bytes) {
    const unsigned char *group = walk_group_bytes(walk);
    rawfile_record record;
    uint32_t position = 0;
    walk->file->synced_end = walk->start + group_bytes + RAWFILE_COMMIT_BYTES;
    while (position < group_bytes) {
        if (!rawfile_decode(group + position, group_bytes - position, walk->start + position, &record)) return RAWFILE_CORRUPT;
        record.group = walk->start;
        if (!walk->args->visit(walk->args->context, &record)) return RAWFILE_REFUSED;
        walk->opened->records++;
        position += record.size;
    }
    walk->opened->groups++;
    walk->start = walk->file->synced_end;
    walk->number++;
    return RAWFILE_OK;
}

static bool tail_has_commit_frame(const rawfile_walk_state *walk, uint32_t left) {
    const unsigned char *tail = walk_group_bytes(walk);
    uint32_t position;
    for (position = 0; position + RAWFILE_COMMIT_BYTES <= left; position += RAWFILE_ALIGN) {
        if (rawfile_is_commit_frame(tail + position, left - position, walk->file->value)) return true;
    }
    return false;
}

static bool longer_than_a_first_group(const rawfile_walk_state *walk, uint64_t left) {
    return walk->start == RAWFILE_HEADER_BYTES && left > RAWFILE_FIRST_GROUP_MAX;
}

static rawfile_rc tail_verdict(rawfile_walk_state *walk, uint64_t left) {
    if (left > (uint64_t)walk->file->group_max + RAWFILE_COMMIT_BYTES) return RAWFILE_CORRUPT;
    if (tail_has_commit_frame(walk, (uint32_t)left)) return RAWFILE_CORRUPT;
    if (longer_than_a_first_group(walk, left)) return RAWFILE_CORRUPT;
    walk->opened->torn_bytes = left;
    if (walk->args->read_only) return RAWFILE_OK;
    return rawfile_cut(walk, walk_group_bytes(walk), left);
}

static rawfile_rc walk_step(rawfile_walk_state *walk, bool *more) {
    uint64_t left = walk->size - walk->start;
    uint64_t limit = (uint64_t)walk->file->group_max + RAWFILE_COMMIT_BYTES;
    uint32_t want = (uint32_t)(left < limit ? left : limit);
    uint32_t position = 0;
    rawfile_rc result;
    *more = left > 0;
    if (!*more) return RAWFILE_OK;
    result = hold_window(walk, want);
    if (result != RAWFILE_OK) return result;
    if (scan_group(walk, want, &position)) return visit_group(walk, position);
    *more = false;
    return tail_verdict(walk, left);
}

rawfile_rc rawfile_walk(rawfile_walk_state *walk) {
    rawfile_rc result = RAWFILE_OK;
    bool more = true;
    while (result == RAWFILE_OK && more) result = walk_step(walk, &more);
    walk->opened->end = walk->start;
    return result;
}
