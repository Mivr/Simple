#include <stdio.h>
#include <string.h>

#include "systems/club/root/app/app.h"
#include "tools/parity/old/parity_old_program.h"
#include "tools/parity/old/src/old_files.h"

static char chunk[PARITY_OLD_CHUNK_BYTES];
static char body_path[PARITY_OLD_PATH_BYTES];

static bool close_clean(FILE *stream, bool fine) {
    bool failed = ferror(stream) != 0;
    return fclose(stream) == 0 && fine && !failed;
}

bool old_files_read(const char *path, char *room, size_t capacity, size_t *length) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return false;
    }
    *length = fread(room, 1, capacity, stream);
    return close_clean(stream, true);
}

bool old_files_write(const char *path, core_str_t bytes) {
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    return close_clean(stream, bytes.len == 0 || fwrite(bytes.ptr, 1, bytes.len, stream) == bytes.len);
}

bool old_files_join(const char *directory, core_str_t name, char *room, size_t capacity) {
    core_buf_t out;
    if (!core_buf_init(&out, room, capacity)) {
        return false;
    }
    core_buf_put_str(&out, core_str_from_cstr(directory));
    core_buf_put_char(&out, '/');
    core_buf_put_str(&out, name);
    return !core_buf_overflow(&out);
}

bool old_files_directory_of(const char *path, char *room, size_t capacity) {
    core_str_t whole = core_str_from_cstr(path);
    size_t end = whole.len;
    core_buf_t out;
    while (end > 0 && whole.ptr[end - 1u] != '/') {
        end--;
    }
    if (!core_buf_init(&out, room, capacity)) {
        return false;
    }
    core_buf_put_str(&out, end == 0 ? core_str_from_cstr(".") : (core_str_t){whole.ptr, end - 1u});
    if (end == 1) {
        core_buf_put_char(&out, '/');
    }
    return !core_buf_overflow(&out);
}

bool old_files_body(void *context, core_str_t path, core_buf_t *into) {
    FILE *stream;
    size_t length = 0;
    if (!old_files_join(context, path, body_path, sizeof body_path)) {
        return false;
    }
    stream = fopen(body_path, "rb");
    if (stream == NULL) {
        return false;
    }
    do {
        length = fread(chunk, 1, sizeof chunk, stream);
        core_buf_put(into, chunk, length);
    } while (length == sizeof chunk && !core_buf_overflow(into));
    return close_clean(stream, true);
}

bool old_files_load_log(ports_kfs_t files, const char *path) {
    FILE *stream = fopen(path, "rb");
    size_t length = 0;
    bool fine = true;
    if (stream == NULL) {
        return false;
    }
    do {
        length = fread(chunk, 1, sizeof chunk, stream);
        fine = files.ops->append_sync(files.ctx, app_log_name(), chunk, length) == PORTS_KFS_OK;
    } while (fine && length == sizeof chunk);
    return close_clean(stream, fine);
}

bool old_files_save_log(ports_kfs_t files, const char *path) {
    FILE *stream = fopen(path, "wb");
    uint64_t offset = 0;
    size_t length = 0;
    bool fine = true;
    if (stream == NULL) {
        return false;
    }
    do {
        fine = files.ops->read_at(files.ctx, app_log_name(), offset, chunk, sizeof chunk, &length) == PORTS_KFS_OK &&
               fwrite(chunk, 1, length, stream) == length;
        offset += length;
    } while (fine && length == sizeof chunk);
    return close_clean(stream, fine);
}

bool old_files_has_log(ports_kfs_t files) {
    size_t length = 0;
    return files.ops->read_at(files.ctx, app_log_name(), 0, NULL, 0, &length) != PORTS_KFS_E_NOT_FOUND;
}
