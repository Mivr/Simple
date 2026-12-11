#include <stdio.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "tools/dump/new/dump_new.h"
#include "tools/dump/new/money/dump_money.h"

enum { CHECK_EXIT_FAILED = 1, CHECK_EXIT_USAGE = 2, CHECK_DIRECTORY_MODE = 0700, CHECK_KEY_ROOM = 64,
       CHECK_REPLAY_BYTES = 9437184 };

static dump_new_work work;
static posix_fs_t directory;
static _Alignas(16) unsigned char memory[CHECK_REPLAY_BYTES];
static FILE *derived_lines;
static uint64_t initial_lines;
static uint64_t initial_equal;

static bool starts_with(core_str_t line, const char *prefix) {
    size_t length = strlen(prefix);
    return line.len >= length && memcmp(line.ptr, prefix, length) == 0;
}

static bool ends_with(core_str_t line, const char *suffix) {
    size_t length = strlen(suffix);
    return line.len >= length && memcmp(line.ptr + line.len - length, suffix, length) == 0;
}

static bool derived_only(core_str_t line) {
    char key[CHECK_KEY_ROOM];
    size_t length = line.len < sizeof key - 1u ? line.len : sizeof key - 1u;
    memcpy(key, line.ptr, length);
    key[length] = 0;
    return dump_new_has_no_old_line(key);
}

static bool write_line(FILE *stream, core_str_t line) {
    return fwrite(line.ptr, 1, line.len, stream) == line.len && fputc('\n', stream) != EOF;
}

static bool print_line(void *context, core_str_t line) {
    (void)context;
    if (derived_only(line)) {
        return derived_lines == NULL || write_line(derived_lines, line);
    }
    if (starts_with(line, "initial ")) {
        initial_lines++;
        initial_equal += ends_with(line, " initial=1") ? 1u : 0u;
        return true;
    }
    return write_line(stdout, line);
}

static int fail(const char *what, int code) {
    fputs(what, stderr);
    fputc('\n', stderr);
    return code;
}

static dump_new_config settings(const char *name) {
    dump_new_config config;
    memset(&config, 0, sizeof config);
    config.application = &club_application;
    config.files = posix_fs_port(&directory);
    config.file_name = core_str_from_cstr(name);
    config.tables = club_host.tables;
    config.memory = memory;
    config.memory_bytes = sizeof memory;
    config.scratch = club_host.scratch;
    config.scratch_bytes = club_host.scratch_bytes;
    config.group_bytes = club_host.group_bytes;
    config.window_bytes = club_host.window_bytes;
    config.sink = (dump_new_sink){NULL, print_line};
    config.work = &work;
    config.families = DUMP_NEW_VENUE | DUMP_NEW_NOTIFY | DUMP_NEW_MONEY | DUMP_NEW_OUTSIDE;
    config.money = dump_money_print;
    return config;
}

static int dump_directory(const char *name) {
    dump_new_config config = settings(name);
    dump_new_report report;
    int code = dump_new_run(&config, &report) == DUMP_NEW_OK ? 0 : fail("the event file could not be dumped", CHECK_EXIT_FAILED);
    if (fflush(stdout) != 0 || (derived_lines != NULL && fflush(derived_lines) != 0)) {
        code = fail("write failed", CHECK_EXIT_FAILED);
    }
    fprintf(stderr, "initial lines %llu, of them initial=1 %llu\n", (unsigned long long)initial_lines,
            (unsigned long long)initial_equal);
    return code;
}

static int dump_with_derived(char **arguments, const char *derived_path) {
    int code;
    if (derived_path != NULL) {
        derived_lines = fopen(derived_path, "w");
        if (derived_lines == NULL) {
            return fail("cannot write the derived lines", CHECK_EXIT_USAGE);
        }
    }
    code = dump_directory(arguments[2]);
    if (derived_lines != NULL && fclose(derived_lines) != 0) {
        code = fail("write failed", CHECK_EXIT_FAILED);
    }
    return code;
}

int main(int count, char **arguments) {
    int code;
    if (count != 3 && count != 4) {
        return fail("usage: check_dump_new <directory> <event file name> [<derived lines file>]", CHECK_EXIT_USAGE);
    }
    if (posix_fs_open(&directory, &posix_fs_sys_libc, NULL, arguments[1], CHECK_DIRECTORY_MODE) != PORTS_KFS_OK) {
        return fail("cannot open the directory", CHECK_EXIT_USAGE);
    }
    code = dump_with_derived(arguments, count == 4 ? arguments[3] : NULL);
    posix_fs_close(&directory);
    return code;
}
