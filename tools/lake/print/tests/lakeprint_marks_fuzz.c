#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/print/lakeprint.h"

enum { FUZZ_TEXT_BYTES = 8192, FUZZ_SYSTEMS_MOST = 64 };

static lakeprint_marks fuzz_first;
static lakeprint_marks fuzz_second;
static char fuzz_built[FUZZ_TEXT_BYTES];
static char fuzz_written[FUZZ_TEXT_BYTES];
static size_t fuzz_built_length;
static size_t fuzz_written_length;

typedef struct fuzz_source {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_source;

static uint8_t next_byte(fuzz_source *source) {
    uint8_t value = 0;
    if (source->position < source->size) value = source->data[source->position];
    source->position++;
    return value;
}

static uint64_t next_number(fuzz_source *source) {
    uint64_t value = 0;
    uint32_t index;
    uint8_t shape = next_byte(source);
    for (index = 0; index < 8; index++) value = (value << 8) | next_byte(source);
    if (shape % 4 == 0) return value % 100u;
    if (shape % 4 == 1) return UINT64_MAX - (value % 4u);
    return shape % 4 == 2 ? value % 70000u : value;
}

static void append(const char *text) {
    size_t length = strlen(text);
    if (length > sizeof fuzz_built - fuzz_built_length) length = sizeof fuzz_built - fuzz_built_length;
    memcpy(fuzz_built + fuzz_built_length, text, length);
    fuzz_built_length += length;
}

static void append_number(uint64_t value) {
    char digits[24];
    uint32_t count = 0;
    char reversed[24];
    do {
        reversed[count] = (char)('0' + (int)(value % 10u));
        count++;
        value /= 10u;
    } while (value > 0);
    for (uint32_t index = 0; index < count; index++) digits[index] = reversed[count - 1 - index];
    digits[count] = '\0';
    append(digits);
}

static void build_text(fuzz_source *source) {
    uint32_t systems = next_byte(source) % FUZZ_SYSTEMS_MOST;
    uint64_t system = 0;
    fuzz_built_length = 0;
    append("lakemarks 1\ncommit ");
    append_number(next_number(source) & ~(uint64_t)(next_byte(source) % 2u == 0 ? 7u : 0u));
    append(" ");
    append_number(next_number(source));
    append(" ");
    append_number(next_number(source) % (next_byte(source) % 2u == 0 ? 4294967296u : UINT64_MAX));
    append("\n");
    for (uint32_t index = 0; index < systems; index++) {
        system += next_byte(source) % 3u == 0 ? 0u : 1u + next_byte(source) % 2048u;
        append("system ");
        append_number(system);
        append(" ");
        append_number(next_number(source));
        append("\n");
    }
}

static void insert_byte(size_t place, char value) {
    if (fuzz_built_length >= sizeof fuzz_built) return;
    memmove(fuzz_built + place + 1, fuzz_built + place, fuzz_built_length - place);
    fuzz_built[place] = value;
    fuzz_built_length++;
}

static void damage_text(fuzz_source *source) {
    uint8_t edits = next_byte(source) % 4u;
    for (uint8_t index = 0; index < edits && fuzz_built_length > 0; index++) {
        size_t place = ((size_t)next_byte(source) * 256u + next_byte(source)) % fuzz_built_length;
        uint8_t value = next_byte(source);
        if (value % 2u == 0) insert_byte(place, value % 4u == 0 ? '0' : ' ');
        if (value % 2u != 0) fuzz_built[place] = (char)next_byte(source);
    }
}

static bool collect(void *context, const char *text, size_t length) {
    (void)context;
    if (length > sizeof fuzz_written - fuzz_written_length) return false;
    memcpy(fuzz_written + fuzz_written_length, text, length);
    fuzz_written_length += length;
    return true;
}

static bool marks_hold(const lakeprint_marks *marks, size_t length) {
    if (marks->marked[0]) return false;
    if (!marks->committed) return length == 0;
    return marks->commit_offset >= 64 && marks->commit_offset % 8u == 0 && marks->group_number > 0;
}

static void check_marks(const char *text, size_t length) {
    static const lakeprint_marks empty;
    if (!lakeprint_marks_read(&fuzz_first, text, length)) {
        if (memcmp(&fuzz_first, &empty, sizeof empty) != 0) abort();
        return;
    }
    if (!marks_hold(&fuzz_first, length)) abort();
    fuzz_written_length = 0;
    if (!lakeprint_marks_write(&fuzz_first, collect, NULL)) abort();
    if (fuzz_written_length != length || memcmp(fuzz_written, text, length) != 0) abort();
    if (!lakeprint_marks_read(&fuzz_second, fuzz_written, fuzz_written_length)) abort();
    if (memcmp(&fuzz_first, &fuzz_second, sizeof fuzz_first) != 0) abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_source source = {data, size, 1};
    if (size == 0) return 0;
    if (data[0] % 2u == 0) {
        fuzz_built_length = size - 1 < sizeof fuzz_built ? size - 1 : sizeof fuzz_built;
        memcpy(fuzz_built, data + 1, fuzz_built_length);
        check_marks(fuzz_built, fuzz_built_length);
        return 0;
    }
    build_text(&source);
    damage_text(&source);
    check_marks(fuzz_built, fuzz_built_length);
    return 0;
}
