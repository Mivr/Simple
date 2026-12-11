#include <stdio.h>

#include "tools/parity/cases/icash/iccase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, LOG_BYTES = 4194304 };

static iccase_old_work work;
static unsigned char log_room[LOG_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

int main(int count, char **arguments) {
    const iccase_def *def = count == 1 ? &iccase_convert_prep : NULL;
    (void)arguments;
    iccase_old_rc result;
    size_t length = 0;
    if (def == NULL) return fail("usage: iccase_old_log (it writes the log of convert_prep)", "", EXIT_USAGE);
    result = iccase_old_run(&work, def);
    if (result != ICCASE_OLD_OK) return fail("the old side failed:", iccase_old_rc_text(result), EXIT_FAILED);
    if (golden_old_read_log(&work.golden, log_room, sizeof log_room, &length) != GOLDEN_OLD_OK) {
        return fail("the old log did not read", "", EXIT_FAILED);
    }
    if (fwrite(log_room, 1, length, stdout) != length) return fail("write failed", "", EXIT_FAILED);
    return 0;
}
