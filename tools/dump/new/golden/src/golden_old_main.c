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

int main(int count, char **arguments) {
    golden_old_log kind;
    if (count != 2) return fail("usage: golden_old empty|rich|seed|venue|notify|money", EXIT_USAGE);
    if (strcmp(arguments[1], "empty") == 0) kind = GOLDEN_OLD_EMPTY;
    else if (strcmp(arguments[1], "rich") == 0) kind = GOLDEN_OLD_RICH;
    else if (strcmp(arguments[1], "seed") == 0) kind = GOLDEN_OLD_SEED;
    else if (strcmp(arguments[1], "venue") == 0) kind = GOLDEN_OLD_VENUE;
    else if (strcmp(arguments[1], "notify") == 0) kind = GOLDEN_OLD_NOTIFY;
    else if (strcmp(arguments[1], "money") == 0) kind = GOLDEN_OLD_MONEY;
    else return fail("usage: golden_old empty|rich|seed|venue|notify|money", EXIT_USAGE);
    if (golden_old_make_log(&work, kind) != GOLDEN_OLD_OK) return fail("the old log could not be made", EXIT_FAILED);
    if (golden_old_dump(&work) != GOLDEN_OLD_OK) return fail("the old dump failed", EXIT_FAILED);
    return write_dump();
}
