#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/parity/cases/money/mocase_facts.h"

enum { EXIT_FAILED = 1, EXIT_USAGE = 2, DIRECTORY_MODE = 0700, FILE_MODE = 0600, LOG_BYTES = 4194304 };

static posix_fs_t directory;
static unsigned char bytes[LOG_BYTES];

static int fail(const char *what, int code) {
    fputs(what, stderr);
    fputc('\n', stderr);
    return code;
}

static bool read_input(const char *path, size_t *length) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    *length = fread(bytes, 1, sizeof bytes, stream);
    return fclose(stream) == 0 && *length > 0 && *length < sizeof bytes;
}

static bool kind_of(const char *word, mocase_facts_kind *kind) {
    static const char *const words[] = {"week", "running", "unmarked", "crowd"};
    static const mocase_facts_kind kinds[] = {MOCASE_FACTS_WEEK, MOCASE_FACTS_RUNNING, MOCASE_FACTS_UNMARKED, MOCASE_FACTS_CROWD};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (strcmp(word, words[index]) == 0) {
            *kind = kinds[index];
            return true;
        }
    }
    return false;
}

static int copy_and_append(const char *input, mocase_facts_kind kind) {
    size_t length = 0;
    ports_kfs_t files = posix_fs_port(&directory);
    core_str_t name = core_str_from_cstr("club.dlog");
    if (!read_input(input, &length)) {
        return fail("cannot read the input log", EXIT_USAGE);
    }
    if (files.ops->replace(files.ctx, name, bytes, length, FILE_MODE) != PORTS_KFS_OK) {
        return fail("cannot write the output log", EXIT_FAILED);
    }
    return mocase_facts_append(files, name, kind) ? 0 : fail("the facts could not be appended", EXIT_FAILED);
}

int main(int count, char **arguments) {
    int code;
    mocase_facts_kind kind;
    if (count != 4 || !kind_of(arguments[3], &kind)) {
        return fail("usage: cases_seed_facts <input log> <output directory> week|running|unmarked|crowd", EXIT_USAGE);
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[2], DIRECTORY_MODE) != PORTS_KFS_OK) {
        return fail("cannot open the output directory", EXIT_USAGE);
    }
    code = copy_and_append(arguments[1], kind);
    posix_fs_close(&directory);
    return code;
}
