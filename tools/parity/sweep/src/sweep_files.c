#include <stdio.h>

#include "tools/parity/sweep/src/sweep_files.h"

static bool close_clean(FILE *stream, bool fine) {
    bool failed = ferror(stream) != 0;
    return fclose(stream) == 0 && fine && !failed;
}

bool sweep_files_read(const char *path, char *room, size_t capacity, size_t *length) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    *length = fread(room, 1, capacity, stream);
    return close_clean(stream, feof(stream) != 0);
}

bool sweep_files_write(const char *path, core_str_t bytes) {
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    return close_clean(stream, bytes.len == 0 || fwrite(bytes.ptr, 1, bytes.len, stream) == bytes.len);
}

bool sweep_files_path(const char *directory, core_str_t name, char *room, size_t capacity) {
    core_buf_t out;
    if (!core_buf_init(&out, room, capacity)) {
        return false;
    }
    core_buf_put_str(&out, core_str_from_cstr(directory));
    core_buf_put_char(&out, '/');
    core_buf_put_str(&out, name);
    core_buf_put_str(&out, core_str_from_cstr(".case"));
    return !core_buf_overflow(&out);
}
