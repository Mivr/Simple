#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/calendar/calcase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, BUNDLE_BYTES = 33554432 };

static calcase_old_work work;
static char bundle_room[BUNDLE_BYTES];
static core_buf_t bundle;

static bool known_group(const char *group) {
    for (size_t index = 0; index < CALCASE_GROUPS; index++) {
        if (strcmp(calcase_groups[index], group) == 0) {
            return true;
        }
    }
    return false;
}

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static int add_case(const calcase_case_def *def) {
    core_str_t case_id;
    calcase_block block;
    calcase_old_rc result = calcase_old_run(&work, def);
    if (result != CALCASE_OLD_OK) {
        return fail("the old side failed:", calcase_old_rc_text(result), EXIT_FAILED);
    }
    if (!calcase_case_id(core_buf_str(&work.text), &case_id)) {
        return fail("a case without an id", "", EXIT_FAILED);
    }
    block = calcase_old_block(&work);
    calcase_bundle_put(&bundle, case_id, &block);
    return 0;
}

static int run_group(const char *group) {
    for (size_t index = 0; index < calcase_case_count; index++) {
        int result = strcmp(calcase_cases[index].group, group) == 0 ? add_case(&calcase_cases[index]) : 0;
        if (result != 0) {
            return result;
        }
    }
    return 0;
}

int main(int count, char **arguments) {
    int result;
    if (count != 2 || !known_group(arguments[1])) {
        return fail("usage: calcase_golden_old <group>", "", EXIT_USAGE);
    }
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room)) {
        return fail("no room", "", EXIT_FAILED);
    }
    result = run_group(arguments[1]);
    if (result == 0 && core_buf_overflow(&bundle)) {
        return fail("the bundle is too large", "", EXIT_FAILED);
    }
    if (result == 0 && fwrite(bundle_room, 1, core_buf_len(&bundle), stdout) != core_buf_len(&bundle)) {
        return fail("write failed", "", EXIT_FAILED);
    }
    return result;
}
