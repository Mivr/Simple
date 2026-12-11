#include <stdio.h>

#include "tools/parity/cases/icash/iccase_new.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2 };

static iccase_new_work work;
static char bundle_room[ICCASE_BUNDLE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static void report_file(void) {
    const char *const verdicts[] = {"clean", "CANARY FOUND", "unreadable"};
    iccase_scan_rc raw = iccase_new_scan(&work, false);
    iccase_scan_rc lake = iccase_new_scan(&work, true);
    fprintf(stderr, "events file %llu bytes; raw %s; lake %s\n", (unsigned long long)iccase_new_file_bytes(&work),
            verdicts[raw], verdicts[lake]);
}

int main(int count, char **arguments) {
    const iccase_def *def = count == 2 ? iccase_case_named(arguments[1]) : NULL;
    iccase_new_rc result;
    iccase_block block;
    core_buf_t bundle;
    if (def == NULL) return fail("usage: iccase_try_new <case name>", "", EXIT_USAGE);
    result = iccase_new_run(&work, def);
    if (result != ICCASE_NEW_OK) return fail("the new side failed:", iccase_new_rc_text(result), EXIT_FAILED);
    block = iccase_new_block(&work);
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room) || !iccase_bundle_put(&bundle, &block)) {
        return fail("the bundle is too large", "", EXIT_FAILED);
    }
    report_file();
    return fwrite(bundle_room, 1, core_buf_len(&bundle), stdout) == core_buf_len(&bundle) ? 0 : EXIT_FAILED;
}
