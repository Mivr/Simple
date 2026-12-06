#ifndef TEXTPARTS_H
#define TEXTPARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { TEXTPARTS_OWNER_BYTES = 16, TEXTPARTS_PART_BYTES = 52, TEXTPARTS_MAX_PARTS = 255 };

typedef struct textparts_part_t {
    uint8_t owner[TEXTPARTS_OWNER_BYTES];
    uint8_t field;
    uint8_t part;
    uint8_t n_parts;
    uint8_t len;
    char text[TEXTPARTS_PART_BYTES];
} textparts_part_t;

_Static_assert(sizeof(textparts_part_t) == 72, "a part fills one 72-byte event payload");
_Static_assert(offsetof(textparts_part_t, text) == 20, "textparts_part_t has no implicit padding");

typedef struct textparts_state_t {
    uint16_t len;
    uint8_t next_part;
    uint8_t n_parts;
} textparts_state_t;

typedef enum textparts_rc_t { TEXTPARTS_MORE = 0, TEXTPARTS_COMPLETE, TEXTPARTS_REFUSED } textparts_rc_t;

size_t textparts_count(core_str_t text);

bool textparts_make(core_str_t text, size_t part, textparts_part_t *out);

bool textparts_part_ok(const textparts_part_t *part);

textparts_rc_t textparts_apply(textparts_state_t *state, char *dst, size_t cap, const textparts_part_t *part);

bool textparts_complete(const textparts_state_t *state);

core_str_t textparts_text(const textparts_state_t *state, const char *dst);
#endif
