#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/monthend/mecase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, BUNDLE_BYTES = 33554432 };

static mecase_old_work work;
static char bundle_room[BUNDLE_BYTES];
static core_buf_t bundle;

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static int add_case(const mecase_def *def) {
    core_str_t case_id;
    core_str_t base;
    mecase_block block;
    mecase_old_rc result = mecase_old_run(&work, def);
    if (result != MECASE_OLD_OK) {
        return fail("the old side failed:", mecase_old_rc_text(result), EXIT_FAILED);
    }
    if (!mecase_case_id(core_buf_str(&work.text), &case_id) || !mecase_seed_base(def->seed, &base)) {
        return fail("a case without an id or a base", "", EXIT_FAILED);
    }
    block = mecase_old_block(&work);
    return mecase_bundle_put(&bundle, case_id, &block, base) ? 0 : fail("the bundle is too large", "", EXIT_FAILED);
}

static int run_group(const char *group) {
    for (size_t index = 0; index < mecase_case_count; index++) {
        int result = strcmp(mecase_cases[index].group, group) == 0 ? add_case(&mecase_cases[index]) : 0;
        if (result != 0) {
            return result;
        }
    }
    return 0;
}

static bool make_base(mecase_seed seed) {
    core_str_t log;
    if (golden_old_make_log(&work.golden, GOLDEN_OLD_EMPTY) != GOLDEN_OLD_OK) {
        return false;
    }
    if (mecase_seed_log(seed, &log) && golden_old_replace_log(&work.golden, (const unsigned char *)log.ptr, log.len) != GOLDEN_OLD_OK) {
        return false;
    }
    work.golden.families = DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY;
    return golden_old_dump(&work.golden) == GOLDEN_OLD_OK;
}

static int write_base(const char *name) {
    for (int seed = MECASE_EMPTY; seed <= MECASE_LEDGER; seed++) {
        if (strcmp(mecase_seed_names[seed], name) != 0) {
            continue;
        }
        if (!make_base((mecase_seed)seed) || fwrite(work.golden.text, 1, work.golden.length, stdout) != work.golden.length) {
            return fail("the base dump failed", name, EXIT_FAILED);
        }
        return 0;
    }
    return fail("no such seed", name, EXIT_USAGE);
}

int main(int count, char **arguments) {
    int result;
    if (count != 3 || (strcmp(arguments[1], "group") != 0 && strcmp(arguments[1], "base") != 0)) {
        return fail("usage: mecase_golden_old group <group> | base <seed>", "", EXIT_USAGE);
    }
    if (strcmp(arguments[1], "base") == 0) {
        return write_base(arguments[2]);
    }
    if (!mecase_has_group(arguments[2]) || !core_buf_init(&bundle, bundle_room, sizeof bundle_room)) {
        return fail("unknown group", arguments[2], EXIT_USAGE);
    }
    result = run_group(arguments[2]);
    if (result == 0 && fwrite(bundle_room, 1, core_buf_len(&bundle), stdout) != core_buf_len(&bundle)) {
        return fail("write failed", "", EXIT_FAILED);
    }
    return result;
}
