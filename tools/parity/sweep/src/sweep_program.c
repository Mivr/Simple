#include "tools/parity/sweep/src/sweep_files.h"
#include "tools/parity/sweep/sweep.h"
#include "tools/parity/sweep/sweep_program.h"

static char list_room[SWEEP_PROGRAM_LIST_BYTES];
static _Alignas(16) char arena_room[SWEEP_ARENA_BYTES];
static char case_room[SWEEP_CASE_BYTES];
static char name_room[256];
static char path_room[SWEEP_PROGRAM_PATH_BYTES];

static const char usage_text[] = "usage: parity_sweep <tools_list.json> <directory>\n";

static sweep_exit say(core_buf_t *report, const char *lead, const char *detail, sweep_exit code) {
    core_buf_put_str(report, core_str_from_cstr(lead));
    core_buf_put_str(report, core_str_from_cstr(detail));
    core_buf_put_char(report, '\n');
    return code;
}

static sweep_exit write_one(const sweep_list_t *list, size_t index, const char *directory, core_buf_t *report) {
    core_buf_t name;
    core_buf_t out;
    sweep_rc result;
    if (!core_buf_init(&name, name_room, sizeof name_room) || !core_buf_init(&out, case_room, sizeof case_room)) {
        return SWEEP_EXIT_USAGE;
    }
    result = sweep_case_name(list, index, &name);
    if (result == SWEEP_OK) {
        result = sweep_write_case(list, index, &out);
    }
    if (result != SWEEP_OK) {
        return say(report, "cannot write a case: ", sweep_rc_text(result), SWEEP_EXIT_FAIL);
    }
    if (!sweep_files_path(directory, core_buf_str(&name), path_room, sizeof path_room) ||
        !sweep_files_write(path_room, core_buf_str(&out))) {
        return say(report, "cannot write ", path_room, SWEEP_EXIT_USAGE);
    }
    return SWEEP_EXIT_OK;
}

static sweep_exit write_all(const sweep_list_t *list, const char *directory, core_buf_t *report) {
    size_t index;
    size_t total = sweep_action_count(list);
    for (index = 0; index < total; index++) {
        sweep_exit result = write_one(list, index, directory, report);
        if (result != SWEEP_EXIT_OK) {
            return result;
        }
    }
    return SWEEP_EXIT_OK;
}

static sweep_exit load_list(sweep_list_t *list, core_arena_t *arena, const char *path, core_buf_t *report) {
    size_t length = 0;
    sweep_rc result;
    if (!sweep_files_read(path, list_room, sizeof list_room, &length)) {
        return say(report, "cannot read ", path, SWEEP_EXIT_USAGE);
    }
    if (!core_arena_init(arena, arena_room, sizeof arena_room)) {
        return SWEEP_EXIT_USAGE;
    }
    result = sweep_load(list, arena, (core_str_t){list_room, length});
    if (result != SWEEP_OK) {
        return say(report, "the tool list is refused: ", sweep_rc_text(result), SWEEP_EXIT_FAIL);
    }
    return SWEEP_EXIT_OK;
}

sweep_exit sweep_program(int count, char **arguments, core_buf_t *report) {
    sweep_list_t list;
    core_arena_t arena;
    sweep_exit result;
    if (count != 3 || arguments == NULL || report == NULL) {
        core_buf_put_str(report, core_str_from_cstr(usage_text));
        return SWEEP_EXIT_USAGE;
    }
    result = load_list(&list, &arena, arguments[1], report);
    return result == SWEEP_EXIT_OK ? write_all(&list, arguments[2], report) : result;
}
