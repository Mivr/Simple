#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/cash/cscase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, CASE_FILE_BYTES = 1048576 };

static cscase_old_work work;
static char case_room[CASE_FILE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static bool seed_of(const char *name, cscase_seed *seed) {
    for (int index = CSCASE_EMPTY; index <= CSCASE_LEDGER; index++) {
        if (strcmp(cscase_seed_names[index], name) == 0) {
            *seed = (cscase_seed)index;
            return true;
        }
    }
    return false;
}

static size_t read_case(const char *path) {
    FILE *stream = fopen(path, "rb");
    size_t length = 0;
    if (stream == NULL) {
        return 0;
    }
    length = fread(case_room, 1, sizeof case_room, stream);
    return fclose(stream) == 0 ? length : 0;
}

int main(int count, char **arguments) {
    cscase_seed seed;
    cscase_old_rc result;
    size_t length;
    cscase_block block;
    if (count != 3 || !seed_of(arguments[2], &seed)) {
        return fail("usage: cscase_try_old <case file> empty|typical|full|ledger", "", EXIT_USAGE);
    }
    length = read_case(arguments[1]);
    result = length == 0 ? CSCASE_OLD_ARG : cscase_old_run_text(&work, seed, (core_str_t){case_room, length});
    if (result != CSCASE_OLD_OK) {
        return fail("the old side failed:", cscase_old_rc_text(result), EXIT_FAILED);
    }
    block = cscase_old_block(&work);
    printf("== transcript\n%.*s== dump\n%.*s", (int)block.transcript.len, block.transcript.ptr, (int)block.dump.len, block.dump.ptr);
    return 0;
}
