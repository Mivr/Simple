#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "tools/dump/new/golden/golden_old.h"

enum { EXIT_USAGE = 2, EXIT_FAILED = 1 };

static golden_old_work work;

static int fail(const char *what, int code) {
    fputs(what, stderr);
    fputc('\n', stderr);
    return code;
}

static int write_dump(void) {
    if (fwrite(work.text, 1, work.length, stdout) != work.length || fflush(stdout) != 0) return fail("write failed", EXIT_FAILED);
    return 0;
}

typedef struct golden_name {
    const char *name;
    golden_old_log kind;
} golden_name;

static const golden_name names[] = {{"empty", GOLDEN_OLD_EMPTY}, {"rich", GOLDEN_OLD_RICH},     {"seed", GOLDEN_OLD_SEED},
                                    {"venue", GOLDEN_OLD_VENUE}, {"notify", GOLDEN_OLD_NOTIFY}, {"money", GOLDEN_OLD_MONEY}, {"viva", GOLDEN_OLD_VIVA}};

static bool kind_of(const char *name, golden_old_log *kind) {
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        if (strcmp(name, names[index].name) != 0) continue;
        *kind = names[index].kind;
        return true;
    }
    return false;
}

int main(int count, char **arguments) {
    golden_old_log kind;
    if (count != 2 || !kind_of(arguments[1], &kind)) return fail("usage: golden_old empty|rich|seed|venue|notify|money|viva", EXIT_USAGE);
    if (golden_old_make_log(&work, kind) != GOLDEN_OLD_OK) return fail("the old log could not be made", EXIT_FAILED);
    if (golden_old_dump(&work) != GOLDEN_OLD_OK) return fail("the old dump failed", EXIT_FAILED);
    return write_dump();
}
