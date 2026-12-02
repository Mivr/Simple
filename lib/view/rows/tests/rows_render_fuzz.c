#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/rows/rows.h"

enum { FUZZ_TAIL_BYTES = ROWS_TAIL_MAX + 16, FUZZ_SMALL_BYTES = 64, FUZZ_HEAD_BYTES = 3 };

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

static void fuzz_check_small(uint32_t bytes, rows_render_rc full) {
    core_buf_t text;
    rows_render_rc small;
    require(core_buf_init(&text, fuzz_small, sizeof fuzz_small));
    core_buf_put_str(&text, core_str_from_cstr("seed"));
    small = rows_render(fuzz_tail, bytes, &text);
    require(small == full || (full == ROWS_RENDERED && small == ROWS_TOO_LONG));
    if (small != ROWS_RENDERED) require(core_buf_len(&text) == 4 && memcmp(fuzz_small, "seed", 4) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t text;
    core_buf_t again;
    uint32_t bytes = fuzz_copy(data, size);
    rows_render_rc first;
    require(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    require(core_buf_init(&again, fuzz_again, sizeof fuzz_again));
    first = rows_render(fuzz_tail, bytes, &text);
    require(first == ROWS_RENDERED || first == ROWS_MALFORMED || first == ROWS_TOO_LONG);
    require(rows_render(fuzz_tail, bytes, &again) == first);
    require(core_buf_len(&text) == core_buf_len(&again) && memcmp(fuzz_text, fuzz_again, core_buf_len(&text)) == 0);
    if (first != ROWS_RENDERED) require(core_buf_len(&text) == 0 && !core_buf_overflow(&text));
    if (first == ROWS_RENDERED) require(core_buf_len(&text) <= ROWS_TEXT_MAX);
    fuzz_check_small(bytes, first);
    return 0;
}
