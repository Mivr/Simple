#include <stdio.h>

#include "tools/parity/cases/sync/sycase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2 };

static sycase_old_work work;
static char bundle_room[SYCASE_BUNDLE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

int main(int count, char **arguments) {
    const sycase_def *def = count == 2 ? sycase_case_named(arguments[1]) : NULL;
    sycase_old_rc result;
    sycase_block block;
    core_buf_t bundle;
    if (def == NULL) return fail("usage: sycase_golden <case name>", "", EXIT_USAGE);
    result = sycase_old_run(&work, def);
    if (result != SYCASE_OLD_OK) return fail("the old side failed:", sycase_old_rc_text(result), EXIT_FAILED);
    block = sycase_old_block(&work);
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room) || !sycase_bundle_put(&bundle, &block)) {
        return fail("the bundle is too large", "", EXIT_FAILED);
    }
    if (fwrite(bundle_room, 1, core_buf_len(&bundle), stdout) != core_buf_len(&bundle)) {
        return fail("write failed", "", EXIT_FAILED);
    }
    return 0;
}
