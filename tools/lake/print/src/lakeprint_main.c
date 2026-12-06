#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_fs/posix_fs.h"
#include "tools/lake/print/lakeprint.h"

enum {
    LAKEPRINT_EXIT_OK = 0,
    LAKEPRINT_EXIT_USAGE = 1,
    LAKEPRINT_EXIT_MARKS = 2,
    LAKEPRINT_EXIT_REPLACED = 3,
    LAKEPRINT_EXIT_UNREADABLE = 4,
    LAKEPRINT_EXIT_DAMAGED = 5,
    LAKEPRINT_EXIT_OUTPUT = 6,
    LAKEPRINT_PATH_BYTES = 4096,
    LAKEPRINT_DIRECTORY_MODE = 0700
};

static _Alignas(8) unsigned char lakeprint_memory[LAKEPRINT_MAX_MEMORY_BYTES];
static char lakeprint_marks_text[LAKEPRINT_MARKS_MAX_BYTES + 1];
static char lakeprint_directory[LAKEPRINT_PATH_BYTES];
static lakeprint_marks lakeprint_current;
static posix_fs_sys_t lakeprint_reading;
static posix_fs_t lakeprint_files;

static int64_t refuse_mkdir(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -EROFS;
}

static int64_t open_for_reading(void *context, int directory, const char *name, posix_fs_open_kind_t kind) {
    if (kind != POSIX_FS_OPEN_READ) return -EROFS;
    return posix_fs_sys_libc.openat(context, directory, name, kind);
}

static int64_t refuse_rename(void *context, int directory, const char *from, const char *target) {
    (void)context;
    (void)directory;
    (void)from;
    (void)target;
    return -EROFS;
}

static int64_t refuse_unlink(void *context, int directory, const char *name) {
    (void)context;
    (void)directory;
    (void)name;
    return -EROFS;
}

static bool write_out(void *context, const char *text, size_t length) {
    (void)context;
    return fwrite(text, 1, length, stdout) == length;
}

static bool read_marks(const char *path) {
    FILE *stream = fopen(path, "rb");
    size_t length;
    bool whole;
    if (stream == NULL) return false;
    length = fread(lakeprint_marks_text, 1, sizeof lakeprint_marks_text, stream);
    whole = length < sizeof lakeprint_marks_text && ferror(stream) == 0;
    if (fclose(stream) != 0 || !whole) return false;
    return lakeprint_marks_read(&lakeprint_current, lakeprint_marks_text, length);
}

static bool split_path(const char *path, core_str_t *name) {
    const char *slash = strrchr(path, '/');
    size_t directory_bytes = slash == NULL ? 0 : (size_t)(slash - path);
    if (directory_bytes >= sizeof lakeprint_directory) return false;
    if (slash == NULL) memcpy(lakeprint_directory, ".", 2);
    if (slash == path) memcpy(lakeprint_directory, "/", 2);
    if (directory_bytes > 0) memcpy(lakeprint_directory, path, directory_bytes);
    if (directory_bytes > 0) lakeprint_directory[directory_bytes] = '\0';
    *name = core_str_from_cstr(slash == NULL ? path : slash + 1);
    return name->len > 0;
}

static bool open_directory(const char *path, core_str_t *name) {
    if (!split_path(path, name)) return false;
    lakeprint_reading = posix_fs_sys_libc;
    lakeprint_reading.mkdir = refuse_mkdir;
    lakeprint_reading.openat = open_for_reading;
    lakeprint_reading.renameat = refuse_rename;
    lakeprint_reading.unlinkat = refuse_unlink;
    return posix_fs_open(&lakeprint_files, &lakeprint_reading, NULL, lakeprint_directory, LAKEPRINT_DIRECTORY_MODE) ==
           PORTS_KFS_OK;
}

static lakeprint_rc print_file(core_str_t name) {
    lakeprint_args args;
    lakeprint_rc result;
    memset(&args, 0, sizeof args);
    args.files = posix_fs_port(&lakeprint_files);
    args.name = name;
    args.write = write_out;
    args.memory = lakeprint_memory;
    args.memory_bytes = sizeof lakeprint_memory;
    result = lakeprint_run(&args, &lakeprint_current);
    posix_fs_close(&lakeprint_files);
    if (fflush(stdout) != 0 && result == LAKEPRINT_OK) return LAKEPRINT_OUTPUT;
    return result;
}

static int exit_of(lakeprint_rc result) {
    static const char *const reasons[] = {"", "bad arguments", "the file under the marks was replaced; nothing printed",
                                          "the raw file cannot be read", "the raw file is damaged",
                                          "the output cannot be written"};
    static const int codes[] = {LAKEPRINT_EXIT_OK,         LAKEPRINT_EXIT_USAGE,   LAKEPRINT_EXIT_REPLACED,
                                LAKEPRINT_EXIT_UNREADABLE, LAKEPRINT_EXIT_DAMAGED, LAKEPRINT_EXIT_OUTPUT};
    if (result != LAKEPRINT_OK) (void)fprintf(stderr, "lakeprint: %s\n", reasons[result]);
    return codes[result];
}

int main(int count, char **arguments) {
    core_str_t name;
    if (count != 3) {
        (void)fputs("usage: lakeprint <raw file> <marks file>\n", stderr);
        return LAKEPRINT_EXIT_USAGE;
    }
    if (!read_marks(arguments[2])) {
        (void)fputs("lakeprint: the marks file cannot be read or is not valid\n", stderr);
        return LAKEPRINT_EXIT_MARKS;
    }
    if (!open_directory(arguments[1], &name)) {
        (void)fputs("lakeprint: the raw file's directory cannot be opened\n", stderr);
        return LAKEPRINT_EXIT_UNREADABLE;
    }
    return exit_of(print_file(name));
}
