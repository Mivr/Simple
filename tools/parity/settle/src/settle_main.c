#include <stdio.h>

#include "tools/parity/settle/settle.h"

enum { ARGUMENTS = 2 };

static char log_room[SETTLE_LOG_BYTES];
static char entries_room[SETTLE_OUT_BYTES];
static char leftovers_room[SETTLE_OUT_BYTES];
static settle_table table;

static bool read_log(const char *path, core_str_t *log) {
    FILE *stream = fopen(path, "rb");
    size_t length;
    if (stream == NULL) return false;
    length = fread(log_room, 1, sizeof log_room, stream);
    if (fclose(stream) != 0 || length == sizeof log_room) return false;
    *log = (core_str_t){log_room, length};
    return true;
}

static bool write_all(core_buf_t *out, FILE *stream) {
    size_t written = fwrite(core_buf_cstr(out), 1, core_buf_len(out), stream);
    return written == core_buf_len(out) && fflush(stream) == 0;
}

int main(int count, char **arguments) {
    core_str_t log;
    core_buf_t entries;
    core_buf_t leftovers;
    settle_exit result;
    if (count != ARGUMENTS || !read_log(arguments[1], &log)) {
        fputs("usage: parity_settle <test log>\n", stderr);
        return SETTLE_EXIT_ERROR;
    }
    if (!core_buf_init(&entries, entries_room, sizeof entries_room) || !core_buf_init(&leftovers, leftovers_room, sizeof leftovers_room)) {
        return SETTLE_EXIT_ERROR;
    }
    result = settle_program(log, &table, &entries, &leftovers);
    if (!write_all(&entries, stdout) || !write_all(&leftovers, stderr)) return SETTLE_EXIT_ERROR;
    return (int)result;
}
