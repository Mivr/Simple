#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/src/lakeprint_state.h"
#include "tools/lake/print/src/lakeprint_text.h"

enum { LAKEPRINT_GROUP_NUMBER_AT = 24, LAKEPRINT_NUMBER_BYTES = 8 };

static lakeprint_rc rc_of(rawfile_rc result) {
    if (result == RAWFILE_OK) return LAKEPRINT_OK;
    return result == RAWFILE_IO ? LAKEPRINT_UNREADABLE : LAKEPRINT_DAMAGED;
}

static lakeprint_rc read_commit(const lakeprint_state *state, uint64_t offset, rawfile_record *commit) {
    const ports_kfs_t *files = &state->args->files;
    size_t got = 0;
    ports_kfs_err_t read = files->ops->read_at(files->ctx, state->args->name, offset, state->origin, RAWFILE_COMMIT_BYTES, &got);
    if (read != PORTS_KFS_OK) return LAKEPRINT_UNREADABLE;
    if (got != RAWFILE_COMMIT_BYTES) return LAKEPRINT_REPLACED;
    if (!rawfile_parse(state->origin, RAWFILE_COMMIT_BYTES, offset, commit)) return LAKEPRINT_REPLACED;
    return commit->type == RAWFILE_COMMIT ? LAKEPRINT_OK : LAKEPRINT_REPLACED;
}

static uint64_t group_number_of(const rawfile_record *commit) {
    uint64_t number = 0;
    uint32_t index;
    for (index = 0; index < LAKEPRINT_NUMBER_BYTES; index++) {
        number |= (uint64_t)commit->bytes[LAKEPRINT_GROUP_NUMBER_AT + index] << (8u * index);
    }
    return number;
}

lakeprint_rc lakeprint_start_after_mark(lakeprint_state *state) {
    const lakeprint_marks *marks = state->marks;
    rawfile_record commit;
    lakeprint_rc result;
    state->start = RAWFILE_HEADER_BYTES;
    if (!marks->committed) return LAKEPRINT_OK;
    if (marks->commit_offset > rawfile_synced_end(&state->file) - RAWFILE_COMMIT_BYTES) return LAKEPRINT_REPLACED;
    result = read_commit(state, marks->commit_offset, &commit);
    if (result != LAKEPRINT_OK) return result;
    if (commit.crc != marks->commit_crc || group_number_of(&commit) != marks->group_number) return LAKEPRINT_REPLACED;
    state->start = marks->commit_offset + RAWFILE_COMMIT_BYTES;
    return LAKEPRINT_OK;
}

static void put_field(lakeprint_line *line, uint64_t value) {
    lakeprint_put_u64(line, value);
    lakeprint_put_char(line, '\t');
}

static void put_row(lakeprint_line *line, const rawfile_record *record) {
    bool received = record->type == RAWFILE_RECEIVED;
    put_field(line, record->system);
    put_field(line, record->head.kind);
    put_field(line, record->head.seq);
    put_field(line, record->head.cause);
    lakeprint_put_i64(line, record->head.time_us);
    lakeprint_put_char(line, '\t');
    put_field(line, received ? 1u : 0u);
    put_field(line, received ? record->origin.system : 0u);
    put_field(line, received ? record->origin.seq : 0u);
    lakeprint_put_hex(line, record->payload, record->head.len);
    lakeprint_put_char(line, '\n');
}

static bool above_mark(const lakeprint_marks *marks, const rawfile_record *record) {
    return !marks->marked[record->system] || record->head.seq > marks->seq[record->system];
}

static lakeprint_rc print_record(lakeprint_state *state, rawfile_record *record) {
    rawfile_rc resolved = RAWFILE_OK;
    if (record->type != RAWFILE_EVENT && record->type != RAWFILE_RECEIVED) return LAKEPRINT_OK;
    if (!above_mark(state->marks, record)) return LAKEPRINT_OK;
    if (record->type == RAWFILE_RECEIVED) {
        resolved = rawfile_resolve(&state->file, record, state->origin, RAWFILE_ORIGIN_WINDOW_BYTES);
    }
    if (resolved != RAWFILE_OK) return rc_of(resolved);
    put_row(&state->line, record);
    state->marks->marked[record->system] = true;
    state->marks->seq[record->system] = record->head.seq;
    return LAKEPRINT_OK;
}

lakeprint_rc lakeprint_print_rows(lakeprint_state *state) {
    rawfile_cursor cursor;
    rawfile_record record;
    rawfile_rc next;
    lakeprint_rc result = LAKEPRINT_OK;
    if (state->start >= state->limit) return LAKEPRINT_OK;
    if (!rawfile_cursor_init(&cursor, state->window, LAKEPRINT_WINDOW_BYTES, state->start)) return LAKEPRINT_ARG;
    next = rawfile_next(&state->file, &cursor, &record);
    while (next == RAWFILE_OK && record.offset < state->limit && result == LAKEPRINT_OK) {
        result = print_record(state, &record);
        if (result == LAKEPRINT_OK) next = rawfile_next(&state->file, &cursor, &record);
    }
    if (result != LAKEPRINT_OK || next == RAWFILE_END) return result;
    return rc_of(next);
}

lakeprint_rc lakeprint_mark_last_commit(lakeprint_state *state) {
    rawfile_record commit;
    lakeprint_rc result;
    if (state->limit <= state->start) return LAKEPRINT_OK;
    result = read_commit(state, state->limit - RAWFILE_COMMIT_BYTES, &commit);
    if (result == LAKEPRINT_REPLACED) return LAKEPRINT_DAMAGED;
    if (result != LAKEPRINT_OK) return result;
    state->marks->committed = true;
    state->marks->commit_offset = commit.offset;
    state->marks->group_number = group_number_of(&commit);
    state->marks->commit_crc = commit.crc;
    return LAKEPRINT_OK;
}
