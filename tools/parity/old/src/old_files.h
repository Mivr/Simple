#ifndef TOOLS_PARITY_OLD_SRC_OLD_FILES_H
#define TOOLS_PARITY_OLD_SRC_OLD_FILES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

bool old_files_read(const char *path, char *room, size_t capacity, size_t *length);
bool old_files_write(const char *path, core_str_t bytes);
bool old_files_join(const char *directory, core_str_t name, char *room, size_t capacity);
bool old_files_directory_of(const char *path, char *room, size_t capacity);
bool old_files_body(void *context, core_str_t path, core_buf_t *into);
bool old_files_load_log(ports_kfs_t files, const char *path);
bool old_files_save_log(ports_kfs_t files, const char *path);
bool old_files_has_log(ports_kfs_t files);

#endif
