#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static const char rawfile_mark_suffix[] = ".poisoned";

enum { RAWFILE_SUFFIX_BYTES = sizeof rawfile_mark_suffix - 1, RAWFILE_DECIMAL_BYTES = 24 };

bool rawfile_mark_name(core_str_t name, char *mark, core_str_t *out) {
    if (name.ptr == NULL || name.len == 0 || name.len > RAWFILE_MAX_NAME_BYTES) return false;
    memcpy(mark, name.ptr, name.len);
    memcpy(mark + name.len, rawfile_mark_suffix, RAWFILE_SUFFIX_BYTES);
    out->ptr = mark;
    out->len = name.len + RAWFILE_SUFFIX_BYTES;
    return true;
}

rawfile_rc rawfile_mark_probe(const rawfile_open_args *args, rawfile_opened *opened) {
    char mark[RAWFILE_MARK_NAME_BYTES];
    core_str_t mark_name;
    size_t size = 0;
    ports_kfs_err_t err;
    if (!rawfile_mark_name(args->name, mark, &mark_name)) return RAWFILE_ARG;
    err = args->files.ops->read_all(args->files.ctx, mark_name, NULL, 0, &size);
    if (err == PORTS_KFS_E_NOT_FOUND) return RAWFILE_OK;
    if (err != PORTS_KFS_OK && err != PORTS_KFS_E_TOO_BIG) return rawfile_rc_of(err);
    if (!args->read_only) return RAWFILE_POISONED;
    opened->poisoned = true;
    return RAWFILE_OK;
}

static uint32_t decimal_of(uint64_t value, char *text) {
    char reversed[RAWFILE_DECIMAL_BYTES];
    uint32_t count = 0;
    uint32_t index;
    do {
        reversed[count++] = (char)('0' + (int)(value % 10u));
        value /= 10u;
    } while (value > 0);
    for (index = 0; index < count; index++) text[index] = reversed[count - 1 - index];
    text[count] = '\n';
    return count + 1;
}

void rawfile_mark_write(ports_kfs_t files, core_str_t name, uint64_t synced_end) {
    char mark[RAWFILE_MARK_NAME_BYTES];
    char text[RAWFILE_DECIMAL_BYTES];
    core_str_t mark_name;
    uint32_t bytes;
    if (!rawfile_mark_name(name, mark, &mark_name)) return;
    bytes = decimal_of(synced_end, text);
    (void)files.ops->replace(files.ctx, mark_name, text, bytes, RAWFILE_FILE_MODE);
}

rawfile_rc rawfile_unpoison(ports_kfs_t files, core_str_t name) {
    char mark[RAWFILE_MARK_NAME_BYTES];
    core_str_t mark_name;
    ports_kfs_err_t err;
    if (files.ops == NULL || !rawfile_mark_name(name, mark, &mark_name)) return RAWFILE_ARG;
    err = files.ops->remove(files.ctx, mark_name);
    if (err == PORTS_KFS_E_NOT_FOUND) return RAWFILE_OK;
    return rawfile_rc_of(err);
}
