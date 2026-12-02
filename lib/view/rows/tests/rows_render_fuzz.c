#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"

enum {
    FUZZ_TAIL_BYTES = ROWS_TAIL_MAX + 16,
    FUZZ_SMALL_BYTES = 64,
    FUZZ_HEAD_BYTES = 3,
    FUZZ_MODES = 7,
    FUZZ_MODE_SPACED = 3,
    FUZZ_MODE_FLAT = 5,
    FUZZ_MODE_MASKED = 6,
    FUZZ_MASKED_HEAD = 8,
    FUZZ_SPACED_HEAD = 7,
    FUZZ_FLAT_HEAD = 6,
    FUZZ_FIRST_PRINTABLE = 0x20,
    FUZZ_DELETE = 0x7F
};

static unsigned char fuzz_tail[FUZZ_TAIL_BYTES];
static char fuzz_text[ROWS_TEXT_MAX + 1];
static char fuzz_again[ROWS_TEXT_MAX + 1];
static char fuzz_small[FUZZ_SMALL_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t fuzz_copy(const uint8_t *data, size_t size) {
    size_t start = 0;
    if (size > 0 && data[0] % 2u == 0) {
        fuzz_tail[0] = ROWS_TAG_ROW;
        fuzz_tail[1] = 0;
        fuzz_tail[2] = 0;
        start = FUZZ_HEAD_BYTES;
    }
    if (size > FUZZ_TAIL_BYTES - start) size = FUZZ_TAIL_BYTES - start;
    if (size > 0) memcpy(fuzz_tail + start, data, size);
    return (uint32_t)(start + size);
}

static uint32_t fuzz_wrap(const uint8_t *data, size_t size, bool spaced) {
    uint32_t head = spaced ? FUZZ_SPACED_HEAD : FUZZ_FLAT_HEAD;
    size_t length = size < ROWS_TAIL_MAX - FUZZ_SPACED_HEAD ? size : ROWS_TAIL_MAX - FUZZ_SPACED_HEAD;
    fuzz_tail[0] = ROWS_TAG_ROW;
    fuzz_tail[1] = 0;
    fuzz_tail[2] = 0;
    fuzz_tail[3] = spaced ? ROWS_TAG_SPACED : ROWS_TAG_LITERAL;
    fuzz_tail[4] = 0;
    fuzz_tail[head - 2] = (unsigned char)(length & 0xFFu);
    fuzz_tail[head - 1] = (unsigned char)(length >> 8u);
    if (length > 0) memcpy(fuzz_tail + head, data, length);
    return head + (uint32_t)length;
}

static void fuzz_check_wrapped(const uint8_t *data, uint32_t length, bool spaced, rows_render_rc first) {
    require(first == ROWS_RENDERED || (first == ROWS_TOO_LONG && length > ROWS_TEXT_MAX));
    if (first != ROWS_RENDERED) return;
    for (uint32_t position = 0; position < length; position++) {
        uint8_t expected = spaced && data[position] < FUZZ_FIRST_PRINTABLE ? (uint8_t)' ' : data[position];
        require((uint8_t)fuzz_text[position] == expected);
    }
}

static uint32_t fuzz_wrap_masked(const uint8_t *data, size_t size) {
    size_t length = size < ROWS_TAIL_MAX - FUZZ_MASKED_HEAD ? size : ROWS_TAIL_MAX - FUZZ_MASKED_HEAD;
    fuzz_tail[0] = ROWS_TAG_ROW;
    fuzz_tail[1] = 0;
    fuzz_tail[2] = 0;
    fuzz_tail[3] = ROWS_TAG_MASKED;
    fuzz_tail[4] = 0;
    fuzz_tail[5] = size > 1 ? data[1] : 0;
    fuzz_tail[6] = (unsigned char)(length & 0xFFu);
    fuzz_tail[7] = (unsigned char)(length >> 8u);
    if (length > 0) memcpy(fuzz_tail + FUZZ_MASKED_HEAD, data, length);
    return FUZZ_MASKED_HEAD + (uint32_t)length;
}

static void fuzz_check_masked(const uint8_t *data, uint32_t length, rows_render_rc first) {
    uint8_t rule = fuzz_tail[5];
    if (rule != ROWS_MASK_SPACE && rule != ROWS_MASK_QUESTION) {
        require(first == ROWS_MALFORMED);
        return;
    }
    require(first == ROWS_RENDERED || (first == ROWS_TOO_LONG && length > ROWS_TEXT_MAX));
    if (first != ROWS_RENDERED) return;
    for (uint32_t position = 0; position < length; position++) {
        bool control = data[position] < FUZZ_FIRST_PRINTABLE || data[position] == FUZZ_DELETE;
        uint8_t mask = rule == ROWS_MASK_SPACE ? (uint8_t)' ' : (uint8_t)'?';
        require((uint8_t)fuzz_text[position] == (control ? mask : data[position]));
    }
}

static void fuzz_check_small(uint32_t bytes, rows_render_rc full) {
    core_buf_t text;
    rows_render_rc small;
    require(core_buf_init(&text, fuzz_small, sizeof fuzz_small));
    core_buf_put_str(&text, core_str_from_cstr("seed"));
    small = rows_render(fuzz_tail, bytes, &text);
    require(small == full || (full == ROWS_RENDERED && small == ROWS_TOO_LONG));
    if (small != ROWS_RENDERED) require(core_buf_len(&text) == 4 && memcmp(fuzz_small, "seed", 4) == 0);
}

static void fuzz_check_mode(const uint8_t *data, uint32_t bytes, uint8_t mode, rows_render_rc first) {
    if (mode == FUZZ_MODE_SPACED) fuzz_check_wrapped(data, bytes - FUZZ_SPACED_HEAD, true, first);
    if (mode == FUZZ_MODE_FLAT) fuzz_check_wrapped(data, bytes - FUZZ_FLAT_HEAD, false, first);
    if (mode == FUZZ_MODE_MASKED) fuzz_check_masked(data, bytes - FUZZ_MASKED_HEAD, first);
}

static uint32_t fuzz_tail_of(const uint8_t *data, size_t size, uint8_t mode) {
    if (mode == FUZZ_MODE_MASKED) return fuzz_wrap_masked(data, size);
    if (mode == FUZZ_MODE_SPACED || mode == FUZZ_MODE_FLAT) return fuzz_wrap(data, size, mode == FUZZ_MODE_SPACED);
    return fuzz_copy(data, size);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t text;
    core_buf_t again;
    uint8_t mode = size > 0 ? (uint8_t)(data[0] % FUZZ_MODES) : 0;
    uint32_t bytes = fuzz_tail_of(data, size, mode);
    rows_render_rc first;
    require(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    require(core_buf_init(&again, fuzz_again, sizeof fuzz_again));
    first = rows_render(fuzz_tail, bytes, &text);
    require(first == ROWS_RENDERED || first == ROWS_MALFORMED || first == ROWS_TOO_LONG);
    require(rows_render(fuzz_tail, bytes, &again) == first);
    require(core_buf_len(&text) == core_buf_len(&again) && memcmp(fuzz_text, fuzz_again, core_buf_len(&text)) == 0);
    if (first != ROWS_RENDERED) require(core_buf_len(&text) == 0 && !core_buf_overflow(&text));
    if (first == ROWS_RENDERED) require(core_buf_len(&text) <= ROWS_TEXT_MAX);
    fuzz_check_mode(data, bytes, mode, first);
    fuzz_check_small(bytes, first);
    return 0;
}
