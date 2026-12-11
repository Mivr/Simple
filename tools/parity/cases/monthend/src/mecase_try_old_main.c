#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/monthend/mecase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, CASE_FILE_BYTES = 1048576 };

static mecase_old_work work;
static char case_room[CASE_FILE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static bool seed_of(const char *name, mecase_seed *seed) {
    for (int index = MECASE_EMPTY; index <= MECASE_LEDGER; index++) {
        if (strcmp(mecase_seed_names[index], name) == 0) {
            *seed = (mecase_seed)index;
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
    mecase_seed seed;
    mecase_old_rc result;
    size_t length;
    mecase_block block;
    if (count != 3 || !seed_of(arguments[2], &seed)) {
        return fail("usage: mecase_try_old <case file> empty|typical|full|ledger", "", EXIT_USAGE);
    }
    length = read_case(arguments[1]);
    result = length == 0 ? MECASE_OLD_ARG : mecase_old_run_text(&work, seed, (core_str_t){case_room, length});
    if (result != MECASE_OLD_OK) {
        return fail("the old side failed:", mecase_old_rc_text(result), EXIT_FAILED);
    }
    block = mecase_old_block(&work);
    printf("== transcript\n%.*s== dump\n%.*s", (int)block.transcript.len, block.transcript.ptr, (int)block.dump.len, block.dump.ptr);
    return 0;
}
