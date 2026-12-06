#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/lake/print/lakeprint.h"
#include "tools/lake/print/src/lakeprint_state.h"
#include "tools/lake/print/src/lakeprint_text.h"

enum { LAKEPRINT_ALIGN = 8 };

static bool note_group(void *context, const rawfile_record *record) {
    uint64_t *last_group = context;
    *last_group = record->group;
    return true;
}

static bool args_fit(const lakeprint_args *args) {
    if (args->files.ops == NULL || args->write == NULL || args->memory == NULL) return false;
    if ((uintptr_t)args->memory % LAKEPRINT_ALIGN != 0) return false;
    return args->memory_bytes >= LAKEPRINT_MIN_MEMORY_BYTES;
}

static lakeprint_rc open_file(lakeprint_state *state) {
    const lakeprint_args *args = state->args;
    rawfile_open_args open_args;
    memset(&open_args, 0, sizeof open_args);
    open_args.files = args->files;
    open_args.name = args->name;
    open_args.guard = &state->guard;
    open_args.read_only = true;
    open_args.buffer = args->memory + LAKEPRINT_FIXED_BYTES;
    open_args.buffer_bytes = args->memory_bytes - LAKEPRINT_FIXED_BYTES;
    open_args.visit = note_group;
    open_args.context = &state->last_group;
    if (rawfile_open(&state->file, &open_args, &state->opened) != RAWFILE_OK) return LAKEPRINT_UNREADABLE;
    return LAKEPRINT_OK;
}

static uint64_t printable_end(const lakeprint_state *state) {
    if (state->opened.torn_bytes > 0) return rawfile_synced_end(&state->file);
    return state->last_group;
}

static void start_state(lakeprint_state *state, const lakeprint_args *args, lakeprint_marks *marks) {
    lakeprint_sink sink = {args->write, args->context};
    char *text;
    memset(state, 0, sizeof *state);
    state->args = args;
    state->marks = marks;
    state->origin = args->memory;
    state->window = args->memory + RAWFILE_ORIGIN_WINDOW_BYTES;
    state->last_group = RAWFILE_HEADER_BYTES;
    memcpy(&text, &state->window, sizeof text);
    lakeprint_line_start(&state->line, sink, text + LAKEPRINT_WINDOW_BYTES, LAKEPRINT_TEXT_BYTES);
}

static lakeprint_rc print_all(lakeprint_state *state) {
    lakeprint_rc result = lakeprint_start_after_mark(state);
    if (result == LAKEPRINT_OK) result = lakeprint_print_rows(state);
    if (result == LAKEPRINT_OK) result = lakeprint_mark_last_commit(state);
    if (!lakeprint_line_end(&state->line) && result == LAKEPRINT_OK) result = LAKEPRINT_OUTPUT;
    if (result == LAKEPRINT_OK && !lakeprint_marks_write(state->marks, state->args->write, state->args->context)) {
        result = LAKEPRINT_OUTPUT;
    }
    return result;
}

lakeprint_rc lakeprint_run(const lakeprint_args *args, lakeprint_marks *marks) {
    lakeprint_state state;
    lakeprint_rc result;
    if (args == NULL || marks == NULL || !args_fit(args)) return LAKEPRINT_ARG;
    start_state(&state, args, marks);
    result = open_file(&state);
    if (result != LAKEPRINT_OK) return result;
    state.limit = printable_end(&state);
    result = print_all(&state);
    rawfile_close(&state.file);
    return result;
}
