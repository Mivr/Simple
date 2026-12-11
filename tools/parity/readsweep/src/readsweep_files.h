#ifndef TOOLS_PARITY_READSWEEP_SRC_READSWEEP_FILES_H
#define TOOLS_PARITY_READSWEEP_SRC_READSWEEP_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

bool readsweep_files_read(const char *path, char *room, size_t capacity, size_t *length);
bool readsweep_files_write(const char *path, core_str_t bytes);

#endif
