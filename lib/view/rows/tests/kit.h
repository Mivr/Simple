#ifndef LIB_VIEW_ROWS_TESTS_KIT_H
#define LIB_VIEW_ROWS_TESTS_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/view/rows/rows.h"

enum { KIT_GUARD_BYTES = 64, KIT_GUARD = 0xA5 };

typedef struct kit_answer {
    call_reply fixed;
    uint32_t prepared;
    bool agreed;
    bool guards_kept;
    rows_render_rc rendered;
    const char *text;
} kit_answer;

extern const uint64_t kit_conn;

const kit_answer *kit_reply(rows_fill_fn fill, const void *subject, uint8_t is_error);
const char *kit_text_of(rows_fill_fn fill, const void *subject);
const unsigned char *kit_tail(void);
rows_render_rc kit_render(const unsigned char *tail, uint32_t bytes);
const char *kit_rendered(void);
size_t kit_rendered_length(void);
char *rows_kit_repeat(char byte, size_t count);

#endif
