#ifndef TOOLS_BENCH_PHASE3_SRC_PHASE3_FILES_H
#define TOOLS_BENCH_PHASE3_SRC_PHASE3_FILES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool phase3_file_read(const char *path, char *room, size_t capacity, size_t *length);
bool phase3_rounds_read(const char *text, uint32_t most, uint32_t *rounds);

#endif
