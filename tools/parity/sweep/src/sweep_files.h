#ifndef TOOLS_PARITY_SWEEP_SRC_SWEEP_FILES_H
#define TOOLS_PARITY_SWEEP_SRC_SWEEP_FILES_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

bool sweep_files_read(const char *path, char *room, size_t capacity, size_t *length);
bool sweep_files_write(const char *path, core_str_t bytes);
bool sweep_files_path(const char *directory, core_str_t name, char *room, size_t capacity);

#endif
