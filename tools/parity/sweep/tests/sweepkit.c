#include <string.h>

#include "tools/parity/golden/tools_list.h"
#include "tools/parity/sweep/tests/sweepkit.h"

static _Alignas(16) char arena_room[SWEEP_ARENA_BYTES];
static char case_room[SWEEP_CASE_BYTES];
static char name_room[128];
static core_arena_t arena;
static sweep_list_t list;
static core_buf_t case_buf;
static bool loaded;

core_str_t sweepkit_golden(void) {
    return (core_str_t){(const char *)golden_tools_list, golden_tools_list_len};
}

const sweep_list_t *sweepkit_list(void) {
    if (!loaded) {
        loaded = core_arena_init(&arena, arena_room, sizeof arena_room) && sweep_load(&list, &arena, sweepkit_golden()) == SWEEP_OK;
    }
    return loaded ? &list : NULL;
}

static bool name_at(size_t index, core_buf_t *name) {
    return core_buf_init(name, name_room, sizeof name_room) && sweep_case_name(sweepkit_list(), index, name) == SWEEP_OK;
}

bool sweepkit_index_of(const char *name, size_t *index) {
    core_buf_t current;
    size_t total = sweep_action_count(sweepkit_list());
    for (*index = 0; *index < total; (*index)++) {
        if (name_at(*index, &current) && core_str_eq(core_buf_str(&current), core_str_from_cstr(name))) {
            return true;
        }
    }
    return false;
}

const char *sweepkit_case(const char *name) {
    size_t index;
    if (!sweepkit_index_of(name, &index) || !core_buf_init(&case_buf, case_room, sizeof case_room)) {
        return NULL;
    }
    return sweep_write_case(sweepkit_list(), index, &case_buf) == SWEEP_OK ? core_buf_cstr(&case_buf) : NULL;
}

size_t sweepkit_lines(const char *text, const char *prefix) {
    core_str_t rest = core_str_from_cstr(text);
    core_str_t line;
    core_str_t tail;
    size_t count = 0;
    bool more = rest.len > 0;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("\n"), &line, &tail);
        if (line.len > 0 && core_str_starts_with(line, core_str_from_cstr(prefix))) {
            count++;
        }
        rest = tail;
    }
    return count;
}

bool sweepkit_has_line(const char *text, const char *line) {
    core_str_t rest = core_str_from_cstr(text);
    core_str_t current;
    core_str_t tail;
    bool more = rest.len > 0;
    while (more) {
        more = core_str_split_once(rest, core_str_from_cstr("\n"), &current, &tail);
        if (core_str_eq(current, core_str_from_cstr(line))) {
            return true;
        }
        rest = tail;
    }
    return false;
}
