#include <string.h>

#include "tools/parity/cases/people/people_cases.h"
#include "tools/parity/golden/tools_list.h"
#include "tools/parity/sweep/sweep.h"

enum { ACTION_NAME_BYTES = 128 };

static _Alignas(16) char arena_room[SWEEP_ARENA_BYTES];
static char sweep_room[SWEEP_CASE_BYTES];
static char name_room[ACTION_NAME_BYTES];
static core_arena_t arena;
static sweep_list_t list;
static bool loaded;

static const char typical_prelude[] =
    "call token:caller01 people.list {}\n"
    "call token:caller01 people.add {\"name\":\"Ana Example\",\"email\":\"ana@example.com\"}\n"
    "call token:caller01 people.add {\"name\":\"Old Example\",\"email\":\"old@example.com\"}\n"
    "call token:caller01 people.remove {\"person\":3}\n"
    "call token:caller01 people.add {\"name\":\"Ivan Example\"}\n";

static const sweep_list_t *load_list(void) {
    core_str_t golden = {(const char *)golden_tools_list, golden_tools_list_len};
    if (!loaded) {
        loaded = core_arena_init(&arena, arena_room, sizeof arena_room) && sweep_load(&list, &arena, golden) == SWEEP_OK;
    }
    return loaded ? &list : NULL;
}

static bool action_index(const sweep_list_t *tools, const char *action, size_t *index) {
    core_buf_t name;
    size_t total = sweep_action_count(tools);
    for (*index = 0; *index < total; (*index)++) {
        bool named = core_buf_init(&name, name_room, sizeof name_room) && sweep_case_name(tools, *index, &name) == SWEEP_OK;
        if (named && core_str_eq(core_buf_str(&name), core_str_from_cstr(action))) {
            return true;
        }
    }
    return false;
}

static bool write_sweep(const char *action, core_str_t *text) {
    core_buf_t room;
    size_t index;
    const sweep_list_t *tools = load_list();
    if (tools == NULL || !action_index(tools, action, &index) || !core_buf_init(&room, sweep_room, sizeof sweep_room)) {
        return false;
    }
    if (sweep_write_case(tools, index, &room) != SWEEP_OK) {
        return false;
    }
    *text = core_buf_str(&room);
    return true;
}

static bool put_variant(core_buf_t *out, core_str_t sweep, const people_case_def *def) {
    core_str_t head;
    core_str_t clock;
    core_str_t rest;
    core_str_t tail;
    if (!core_str_split_once(sweep, core_str_from_cstr("\n"), &head, &tail) ||
        !core_str_split_once(tail, core_str_from_cstr("\n"), &clock, &rest)) {
        return false;
    }
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr(def->suffix));
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, clock);
    core_buf_put_char(out, '\n');
    if (def->origin == PEOPLE_FROM_SWEEP_TYPICAL) {
        core_buf_put_str(out, core_str_from_cstr(typical_prelude));
    }
    core_buf_put_str(out, rest);
    return !core_buf_overflow(out);
}

bool people_case_text(const people_case_def *def, core_buf_t *out) {
    core_str_t sweep;
    if (def == NULL || out == NULL) {
        return false;
    }
    if (def->origin == PEOPLE_FROM_FILE) {
        core_buf_put(out, def->file, *def->file_length);
        return !core_buf_overflow(out);
    }
    return write_sweep(def->action, &sweep) && put_variant(out, sweep, def);
}

bool people_case_id(core_str_t text, core_str_t *case_id) {
    core_str_t head;
    core_str_t tail;
    core_str_t prefix = core_str_from_cstr("case ");
    if (!core_str_starts_with(text, prefix) || !core_str_split_once(text, core_str_from_cstr("\n"), &head, &tail)) {
        return false;
    }
    *case_id = (core_str_t){head.ptr + prefix.len, head.len - prefix.len};
    return case_id->len > 0;
}
