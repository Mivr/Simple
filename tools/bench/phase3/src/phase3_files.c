#include <stdio.h>

#include "tools/bench/phase3/src/phase3_files.h"

bool phase3_file_read(const char *path, char *room, size_t capacity, size_t *length) {
    FILE *stream = fopen(path, "rb");
    bool whole;
    bool failed;
    if (stream == NULL) {
        return false;
    }
    *length = fread(room, 1, capacity, stream);
    whole = *length < capacity || fgetc(stream) == EOF;
    failed = ferror(stream) != 0;
    return fclose(stream) == 0 && whole && !failed;
}

bool phase3_rounds_read(const char *text, uint32_t most, uint32_t *rounds) {
    uint64_t value = 0;
    size_t index = 0;
    for (; text[index] >= '0' && text[index] <= '9' && value <= most; index++) {
        value = value * 10u + (uint64_t)(text[index] - '0');
    }
    if (index == 0 || text[index] != '\0' || value > most) {
        return false;
    }
    *rounds = (uint32_t)value;
    return true;
}
