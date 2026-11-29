#include <string.h>

#include "lib/ds/textparts/textparts.h"

enum { TPFX_TEXT_CAP = 4 * TEXTPARTS_MAX_PARTS * TEXTPARTS_PART_BYTES };

void tpfx_reset(void);
void tpfx_add(const char *ch, size_t times);
void tpfx_add_bytes(const char *bytes, size_t n);
core_str_t tpfx_text(void);
bool tpfx_round_trip(core_str_t text);
textparts_part_t tpfx_part(size_t part, size_t n_parts, const char *text);

static char g_text[TPFX_TEXT_CAP];
static size_t g_len;
static char g_dst[TEXTPARTS_MAX_PARTS * TEXTPARTS_PART_BYTES];

void tpfx_reset(void) {
    memset(g_text, 0x5A, sizeof g_text);
    g_len = 0;
}

void tpfx_add_bytes(const char *bytes, size_t n) {
    if (g_len + n <= sizeof g_text) {
        memcpy(g_text + g_len, bytes, n);
        g_len += n;
    }
}

void tpfx_add(const char *ch, size_t times) {
    size_t k;
    for (k = 0; k < times; k++) {
        tpfx_add_bytes(ch, strlen(ch));
    }
}

core_str_t tpfx_text(void) {
    return (core_str_t){g_text, g_len};
}

static bool apply_all(core_str_t text, size_t n, textparts_state_t *state) {
    size_t k;
    for (k = 0; k < n; k++) {
        textparts_part_t p;
        textparts_rc_t want = (k + 1 == n) ? TEXTPARTS_COMPLETE : TEXTPARTS_MORE;
        if (!textparts_make(text, k, &p) || textparts_apply(state, g_dst, sizeof g_dst, &p) != want) {
            return false;
        }
    }
    return true;
}

bool tpfx_round_trip(core_str_t text) {
    textparts_state_t state = {0, 0, 0};
    size_t n = textparts_count(text);
    if (n == 0 || !apply_all(text, n, &state)) {
        return false;
    }
    return core_str_eq(textparts_text(&state, g_dst), text);
}

textparts_part_t tpfx_part(size_t part, size_t n_parts, const char *text) {
    textparts_part_t p;
    size_t len = strlen(text);
    memset(&p, 0, sizeof p);
    p.part = (uint8_t)part;
    p.n_parts = (uint8_t)n_parts;
    p.len = (uint8_t)len;
    memcpy(p.text, text, len < sizeof p.text ? len : sizeof p.text);
    return p;
}
