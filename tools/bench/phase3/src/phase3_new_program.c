#include <string.h>

#include "tools/bench/phase3/phase3_new.h"
#include "tools/bench/phase3/phase3_new_program.h"
#include "tools/bench/phase3/src/phase3_files.h"

static phase3_plan_room plan_room;
static phase3_replay_room replay_room;
static char file_room[PHASE3_DATA_BYTES / 2u];

static const char usage_text[] =
    "usage: phase3_new plan\n"
    "       phase3_new replay <event file> verify|fold|refold <rounds>\n";

static phase3_new_exit say(core_buf_t *out, const char *lead, const char *detail, phase3_new_exit code) {
    core_buf_put_str(out, core_str_from_cstr(lead));
    core_buf_put_str(out, core_str_from_cstr(detail));
    core_buf_put_char(out, '\n');
    return code;
}

static bool pass_of(const char *word, phase3_pass *pass) {
    static const char *const words[] = {"verify", "fold", "refold"};
    for (uint32_t index = 0; index < 3u; index++) {
        if (strcmp(word, words[index]) == 0) {
            *pass = (phase3_pass)index;
            return true;
        }
    }
    return false;
}

static phase3_new_exit print_plan(core_buf_t *out) {
    if (!phase3_plan_print(&plan_room, out)) {
        return say(out, "the plan did not build or print", "", PHASE3_NEW_EXIT_FAIL);
    }
    return PHASE3_NEW_EXIT_OK;
}

static phase3_new_exit replay(char **arguments, core_buf_t *out) {
    phase3_pass pass = PHASE3_VERIFY;
    uint32_t rounds = 0;
    size_t length = 0;
    bool fine;
    if (!pass_of(arguments[3], &pass) || !phase3_rounds_read(arguments[4], PHASE3_ROUNDS_MAX, &rounds)) {
        return say(out, usage_text, "", PHASE3_NEW_EXIT_USAGE);
    }
    if (!phase3_file_read(arguments[2], file_room, sizeof file_room, &length)) {
        return say(out, "cannot read ", arguments[2], PHASE3_NEW_EXIT_USAGE);
    }
    fine = phase3_replay_run(&replay_room, (core_str_t){file_room, length}, pass, rounds);
    phase3_replay_print(&replay_room, out);
    return fine ? PHASE3_NEW_EXIT_OK : PHASE3_NEW_EXIT_FAIL;
}

phase3_new_exit phase3_new_program(int count, char **arguments, core_buf_t *out) {
    if (arguments == NULL || count < 2) {
        return say(out, usage_text, "", PHASE3_NEW_EXIT_USAGE);
    }
    if (count == 2 && strcmp(arguments[1], "plan") == 0) {
        return print_plan(out);
    }
    if (count == 5 && strcmp(arguments[1], "replay") == 0) {
        return replay(arguments, out);
    }
    return say(out, usage_text, "", PHASE3_NEW_EXIT_USAGE);
}
