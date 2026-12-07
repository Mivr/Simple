#include <stdio.h>
#include <string.h>

#include "tools/parity/cases/books/bocase_old.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, CASE_FILE_BYTES = 1048576 };

static bocase_old_work work;
static char case_room[CASE_FILE_BYTES];

static int fail(const char *what, const char *detail, int code) {
    fprintf(stderr, "%s %s\n", what, detail);
    return code;
}

static bool seed_of(const char *name, bocase_seed *seed) {
    for (int index = BOCASE_EMPTY; index <= BOCASE_STORY; index++) {
        if (strcmp(bocase_seed_names[index], name) == 0) {
            *seed = (bocase_seed)index;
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
    bocase_seed seed;
    bocase_old_rc result;
    size_t length;
    bocase_block block;
    if (count != 3 || !seed_of(arguments[2], &seed)) {
        return fail("usage: bocase_try_old <case file> empty|typical|full|story", "", EXIT_USAGE);
    }
    length = read_case(arguments[1]);
    result = length == 0 ? BOCASE_OLD_ARG : bocase_old_run_text(&work, seed, (core_str_t){case_room, length});
    if (result != BOCASE_OLD_OK) {
        return fail("the old side failed:", bocase_old_rc_text(result), EXIT_FAILED);
    }
    block = bocase_old_block(&work);
    printf("== transcript\n%.*s== dump\n%.*s", (int)block.transcript.len, block.transcript.ptr, (int)block.dump.len, block.dump.ptr);
    return 0;
}
