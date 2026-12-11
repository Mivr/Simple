#include <stdio.h>

#include "tools/parity/cases/d1/d1case_new.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2 };

static d1case_new_work work;
static char bundle_room[D1CASE_BUNDLE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static void report_file(void) {
    const char *const verdicts[] = {"clean", "CANARY FOUND", "unreadable"};
    d1case_scan_rc raw = d1case_new_scan(&work, false);
    d1case_scan_rc lake = d1case_new_scan(&work, true);
    fprintf(stderr, "events file %llu bytes; raw %s; lake %s\n", (unsigned long long)d1case_new_file_bytes(&work),
            verdicts[raw], verdicts[lake]);
}

static bool keep_file(const char *path) {
    static char chunk[65536];
    ports_kfs_t files = simfs_port(&work.files);
    uint64_t offset = 0;
    size_t length = 0;
    FILE *out = fopen(path, "wb");
    if (out == NULL) return false;
    do {
        if (files.ops->read_at(files.ctx, parity_new_file_name(), offset, chunk, sizeof chunk, &length) != PORTS_KFS_OK) break;
        if (fwrite(chunk, 1, length, out) != length) break;
        offset += length;
    } while (length > 0);
    return fclose(out) == 0 && length == 0;
}

int main(int count, char **arguments) {
    const d1case_def *def = count == 2 || count == 3 ? d1case_case_named(arguments[1]) : NULL;
    d1case_new_rc result;
    d1case_block block;
    core_buf_t bundle;
    if (def == NULL) return fail("usage: d1case_try_new <case name> [events file]", "", EXIT_USAGE);
    result = d1case_new_run(&work, def);
    if (result != D1CASE_NEW_OK) return fail("the new side failed:", d1case_new_rc_text(result), EXIT_FAILED);
    block = d1case_new_block(&work);
    if (!core_buf_init(&bundle, bundle_room, sizeof bundle_room) || !d1case_bundle_put(&bundle, &block)) {
        return fail("the bundle is too large", "", EXIT_FAILED);
    }
    report_file();
    if (count == 3 && !keep_file(arguments[2])) return fail("the events file was not written", arguments[2], EXIT_FAILED);
    return fwrite(bundle_room, 1, core_buf_len(&bundle), stdout) == core_buf_len(&bundle) ? 0 : EXIT_FAILED;
}
