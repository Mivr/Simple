#include <stdio.h>

#include "tools/parity/readsweep/src/readsweep_files.h"

static bool close_clean(FILE *stream, bool fine) {
    bool failed = ferror(stream) != 0;
    return fclose(stream) == 0 && fine && !failed;
}

bool readsweep_files_read(const char *path, char *room, size_t capacity, size_t *length) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) return false;
    *length = fread(room, 1, capacity, stream);
    return close_clean(stream, feof(stream) != 0);
}

bool readsweep_files_write(const char *path, core_str_t bytes) {
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) return false;
    return close_clean(stream, bytes.len == 0 || fwrite(bytes.ptr, 1, bytes.len, stream) == bytes.len);
}
