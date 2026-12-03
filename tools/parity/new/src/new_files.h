#ifndef TOOLS_PARITY_NEW_SRC_NEW_FILES_H
#define TOOLS_PARITY_NEW_SRC_NEW_FILES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

bool new_files_read(const char *path, char *room, size_t capacity, size_t *length);
bool new_files_write(const char *path, core_str_t bytes);
bool new_files_directory_of(const char *path, char *room, size_t capacity);
bool new_files_body(void *context, core_str_t path, core_buf_t *into);
bool new_files_load(ports_kfs_t files, core_str_t name, const char *path);
bool new_files_save(ports_kfs_t files, core_str_t name, const char *path);
bool new_files_has(ports_kfs_t files, core_str_t name);

#endif
