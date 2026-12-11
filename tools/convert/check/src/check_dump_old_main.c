#include <stdio.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/dump/old/dump_old.h"

enum { CHECK_EXIT_FAILED = 1, CHECK_EXIT_USAGE = 2, CHECK_DIRECTORY_MODE = 0700 };

static hub_t hub;
static dump_old_writer writer;
static posix_fs_t directory;
static _Alignas(64) unsigned char memory[DUMP_OLD_MEMORY_BYTES];

static bool print_line(void *context, core_str_t line) {
    (void)context;
    return fwrite(line.ptr, 1, line.len, stdout) == line.len && fputc('\n', stdout) != EOF;
}

static int fail(const char *what, int code) {
    fputs(what, stderr);
    fputc('\n', stderr);
    return code;
}

static int dump_directory(void) {
    dump_old_families(&writer, DUMP_OLD_VENUE | DUMP_OLD_NOTIFY | DUMP_OLD_MONEY);
    dump_old_config config = {&hub, memory, sizeof memory, posix_fs_port(&directory), {NULL, print_line}, &writer};
    dump_old_report report;
    int code = dump_old_run(&config, &report) == DUMP_OLD_OK ? 0 : fail("the old log could not be dumped", CHECK_EXIT_FAILED);
    if (fflush(stdout) != 0) {
        code = fail("write failed", CHECK_EXIT_FAILED);
    }
    return code;
}

int main(int count, char **arguments) {
    int code;
    if (count != 2) {
        return fail("usage: check_dump_old <directory of club.dlog>", CHECK_EXIT_USAGE);
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[1], CHECK_DIRECTORY_MODE) != PORTS_KFS_OK) {
        return fail("cannot open the directory", CHECK_EXIT_USAGE);
    }
    code = dump_directory();
    posix_fs_close(&directory);
    return code;
}
