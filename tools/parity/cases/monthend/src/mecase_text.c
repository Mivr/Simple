#include <string.h>

#include "tools/parity/cases/monthend/mecase_cases.h"
#include "tools/parity/golden/tools_list.h"
#include "tools/parity/sweep/sweep.h"

enum { ACTION_NAME_BYTES = 128 };

static const char probe_calls[] =
    "call token:caller01 monthend.status {\"month\":\"2026-11\"}\n"
    "call token:caller01 monthend.devices {\"month\":\"2026-11\"}\n"
    "call token:caller01 monthend.fiscal {\"month\":\"2026-11\"}\n"
    "call token:caller01 monthend.pnl {\"month\":\"2026-11\",\"view\":\"both\"}\n"
    "call token:caller01 monthend.export {\"month\":\"2026-11\",\"part\":\"manifest\"}\n";

static _Alignas(16) char arena_room[SWEEP_ARENA_BYTES];
static char sweep_room[SWEEP_CASE_BYTES];
static char name_room[ACTION_NAME_BYTES];
static core_arena_t arena;
static sweep_list_t list;
static bool loaded;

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

static bool put_probe(core_buf_t *out) {
    core_buf_put_str(out, core_str_from_cstr(probe_calls));
    return !core_buf_overflow(out);
}

static bool put_suffixed(core_buf_t *out, core_str_t text, const char *suffix) {
    core_str_t head;
    core_str_t tail;
    if (!core_str_split_once(text, core_str_from_cstr("\n"), &head, &tail)) {
        return false;
    }
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr(suffix));
    core_buf_put_char(out, '\n');
    core_buf_put_str(out, tail);
    return put_probe(out);
}

static bool put_sweep(core_buf_t *out, core_str_t text, const char *suffix) {
    core_str_t line;
    core_str_t head;
    core_str_t tail;
    core_str_t rest;
    if (!core_str_split_once(text, core_str_from_cstr("\n"), &head, &tail) || !core_str_split_once(tail, core_str_from_cstr("\n"), &line, &rest)) {
        return false;
    }
    core_buf_put_str(out, head);
    core_buf_put_str(out, core_str_from_cstr(suffix));
    core_buf_put_str(out, core_str_from_cstr("\nat 1796119200\n"));
    core_buf_put_str(out, rest);
    return put_probe(out);
}

bool mecase_case_text(const mecase_def *def, core_buf_t *out) {
    core_str_t text;
    if (def == NULL || out == NULL) {
        return false;
    }
    if (def->origin == MECASE_FROM_FILE) {
        return put_suffixed(out, (core_str_t){(const char *)def->file, *def->file_length}, def->suffix);
    }
    return write_sweep(def->action, &text) && put_sweep(out, text, def->suffix);
}

bool mecase_case_id(core_str_t text, core_str_t *case_id) {
    core_str_t head;
    core_str_t tail;
    core_str_t prefix = core_str_from_cstr("case ");
    if (!core_str_starts_with(text, prefix) || !core_str_split_once(text, core_str_from_cstr("\n"), &head, &tail)) {
        return false;
    }
    *case_id = (core_str_t){head.ptr + prefix.len, head.len - prefix.len};
    return case_id->len > 0;
}
