#include <stdio.h>

#include "tools/parity/cases/d1/d1case_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2 };

static d1case_old_work work;
static char bundle_room[D1CASE_BUNDLE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

int main(int count, char **arguments) {
    const d1case_def *def = count == 2 ? d1case_case_named(arguments[1]) : NULL;
    d1case_old_rc result;
    d1case_block block;
    core_buf_t bundle;
    if (def == NULL) return fail("usage: d1case_golden <case name>", "", EXIT_USAGE);
    result = d1case_old_run(&work, def);
    if (result != D1CASE_OLD_OK) return fail("the old side failed:", d1case_old_rc_text(result), EXIT_FAILED);
    block = d1case_old_block(&work);
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room) || !d1case_bundle_put(&bundle, &block)) {
        return fail("the bundle is too large", "", EXIT_FAILED);
    }
    if (fwrite(bundle_room, 1, core_buf_len(&bundle), stdout) != core_buf_len(&bundle)) {
        return fail("write failed", "", EXIT_FAILED);
    }
    return 0;
}
