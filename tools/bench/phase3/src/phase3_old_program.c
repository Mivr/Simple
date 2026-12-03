#include <string.h>

#include "tools/bench/phase3/phase3_old.h"
#include "tools/bench/phase3/phase3_old_program.h"
#include "tools/bench/phase3/src/phase3_files.h"

static phase3_old_room old_room;
static char log_room[PHASE3_OLD_DATA_BYTES / 2u];

static const char usage_text[] = "usage: phase3_old replay <old log> <rounds>\n";

static phase3_old_exit say(core_buf_t *out, const char *lead, const char *detail, phase3_old_exit code) {
    core_buf_put_str(out, core_str_from_cstr(lead));
    core_buf_put_str(out, core_str_from_cstr(detail));
    core_buf_put_char(out, '\n');
    return code;
}

static phase3_old_exit replay(char **arguments, core_buf_t *out) {
    uint32_t rounds = 0;
    size_t length = 0;
    bool fine;
    if (!phase3_rounds_read(arguments[3], PHASE3_OLD_ROUNDS_MAX, &rounds)) {
        return say(out, usage_text, "", PHASE3_OLD_EXIT_USAGE);
    }
    if (!phase3_file_read(arguments[2], log_room, sizeof log_room, &length)) {
        return say(out, "cannot read ", arguments[2], PHASE3_OLD_EXIT_USAGE);
    }
    fine = phase3_old_replay(&old_room, (core_str_t){log_room, length}, rounds);
    phase3_old_print(&old_room, out);
    return fine ? PHASE3_OLD_EXIT_OK : PHASE3_OLD_EXIT_FAIL;
}

phase3_old_exit phase3_old_program(int count, char **arguments, core_buf_t *out) {
    if (arguments != NULL && count == 4 && strcmp(arguments[1], "replay") == 0) {
        return replay(arguments, out);
    }
    return say(out, usage_text, "", PHASE3_OLD_EXIT_USAGE);
}
