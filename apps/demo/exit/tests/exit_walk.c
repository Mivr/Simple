#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit.h"

enum { WALK_BUFFER_BYTES = 192 * 1024, WALK_SYSTEMS = 2, WALK_HOPS = 16 };

exit_record exit_records[EXIT_RECORDS];

static _Alignas(8) unsigned char walk_buffer[WALK_BUFFER_BYTES];
static uint32_t by_seq[WALK_SYSTEMS][EXIT_RECORDS + 1];

typedef struct walk_state {
    uint32_t count;
} walk_state;

static bool stepped(const exit_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static void index_record(uint32_t index) {
    const exit_record *record = &exit_records[index];
    if (!stepped(record) || record->system >= WALK_SYSTEMS || record->seq > EXIT_RECORDS) return;
    by_seq[record->system][record->seq] = index;
}

static bool keep_record(void *context, const rawfile_record *record) {
    walk_state *state = context;
    exit_record *kept;
    if (state->count >= EXIT_RECORDS) return false;
    kept = &exit_records[state->count];
    memset(kept, 0, sizeof *kept);
    kept->type = record->type;
    kept->system = record->system == 0 ? EXIT_NONE : (uint16_t)(record->system - 1u);
    kept->kind = record->head.kind;
    kept->size = record->size;
    kept->len = record->head.len;
    kept->seq = record->head.seq;
    kept->cause = record->head.cause;
    kept->time_us = record->head.time_us;
    kept->offset = record->offset;
    kept->group = record->group;
    kept->origin = record->origin;
    kept->origin.system = record->origin.system == 0 ? EXIT_NONE : (uint16_t)(record->origin.system - 1u);
    if (record->payload != NULL) memcpy(kept->payload, record->payload, kept->len < EXIT_PAYLOAD_COPY ? kept->len : EXIT_PAYLOAD_COPY);
    index_record(state->count++);
    return true;
}

uint32_t exit_walk(void) {
    rawfile file;
    rawfile_guard guard = {.poisoned = false};
    rawfile_opened opened;
    walk_state state = {.count = 0};
    rawfile_open_args args = {.files = simfs_port(&exit_fs), .name = exit_file_name(), .guard = &guard,
                              .read_only = true, .buffer = walk_buffer, .buffer_bytes = sizeof walk_buffer,
                              .visit = keep_record, .context = &state};
    for (uint32_t system = 0; system < WALK_SYSTEMS; system++) memset(by_seq[system], 0xFF, sizeof by_seq[system]);
    if (rawfile_open(&file, &args, &opened) != RAWFILE_OK) return EXIT_NOT_FOUND;
    rawfile_close(&file);
    return state.count;
}

uint32_t exit_find(uint32_t count, uint16_t system, uint64_t seq) {
    uint32_t index;
    if (system >= WALK_SYSTEMS || seq == 0 || seq > EXIT_RECORDS) return EXIT_NOT_FOUND;
    index = by_seq[system][seq];
    if (index >= count || !stepped(&exit_records[index])) return EXIT_NOT_FOUND;
    if (exit_records[index].system != system || exit_records[index].seq != seq) return EXIT_NOT_FOUND;
    return index;
}

static bool is_ask(const exit_record *record) {
    return record->type == RAWFILE_EVENT && record->system == DEMO_KIOSK && record->kind == DESK_ASK &&
           record->cause == 0;
}

uint32_t exit_root_ask(uint32_t count, uint16_t system, uint64_t seq) {
    for (uint32_t hop = 0; hop < WALK_HOPS; hop++) {
        uint32_t index = exit_find(count, system, seq);
        const exit_record *record;
        if (index == EXIT_NOT_FOUND) return EXIT_NOT_FOUND;
        record = &exit_records[index];
        if (is_ask(record)) return index;
        if (record->cause >= record->seq) return EXIT_NOT_FOUND;
        if (record->cause != 0) {
            seq = record->cause;
        } else if (record->type == RAWFILE_RECEIVED) {
            system = record->origin.system;
            seq = record->origin.seq;
        } else {
            return EXIT_NOT_FOUND;
        }
    }
    return EXIT_NOT_FOUND;
}

uint32_t exit_count_kind(uint32_t count, uint16_t system, uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count && index < EXIT_RECORDS; index++) {
        const exit_record *record = &exit_records[index];
        if (stepped(record) && record->system == system && record->kind == kind) found++;
    }
    return found;
}

desk_ask exit_ask_payload(const exit_record *record) {
    desk_ask ask;
    memcpy(&ask, record->payload, sizeof ask);
    return ask;
}

desk_answer exit_answer_payload(const exit_record *record) {
    desk_answer answer;
    memcpy(&answer, record->payload, sizeof answer);
    return answer;
}
