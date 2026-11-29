#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"

enum {
    MAX_INPUT = 4 * TEXTPARTS_MAX_PARTS * TEXTPARTS_PART_BYTES,
    DST_CAP = TEXTPARTS_MAX_PARTS * TEXTPARTS_PART_BYTES
};

static char g_dst[DST_CAP];
static char g_dst_before[DST_CAP];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static void require_identical_makes(core_str_t text, size_t part, const textparts_part_t *made) {
    textparts_part_t again;
    memset(&again, 0xA5, sizeof again);
    require(textparts_make(text, part, &again));
    require(memcmp(&again, made, sizeof again) == 0);
}

static void require_part_applies(core_str_t text, size_t k, size_t n, textparts_state_t *state) {
    textparts_part_t p;
    textparts_rc_t want = (k + 1 == n) ? TEXTPARTS_COMPLETE : TEXTPARTS_MORE;
    memset(&p, 0x5A, sizeof p);
    require(textparts_make(text, k, &p));
    require(textparts_part_ok(&p) && p.part == k && p.n_parts == n);
    require_identical_makes(text, k, &p);
    require(textparts_apply(state, g_dst, sizeof g_dst, &p) == want);
}

static void require_text_round_trips(core_str_t text) {
    textparts_state_t state = {0, 0, 0};
    textparts_part_t p;
    size_t n = textparts_count(text);
    size_t k;
    require(n <= TEXTPARTS_MAX_PARTS);
    require(!textparts_make(text, n, &p));
    for (k = 0; k < n; k++) {
        require_part_applies(text, k, n, &state);
    }
    require(n == 0 || core_str_eq(textparts_text(&state, g_dst), text));
}

static void require_accepted_shape(const textparts_state_t *state, size_t cap, const textparts_part_t *p,
                                   textparts_rc_t rc) {
    require(textparts_part_ok(p) && state->len <= cap && state->len >= p->len);
    require(state->n_parts == p->n_parts && state->next_part == p->part + 1);
    require(memcmp(g_dst + state->len - p->len, p->text, p->len) == 0);
    require((rc == TEXTPARTS_COMPLETE) == textparts_complete(state));
}

static void require_completed_text_is_valid(const textparts_state_t *state) {
    core_str_t text = textparts_text(state, g_dst);
    size_t n = textparts_count(text);
    require(text.len == state->len && n >= 1 && n <= state->n_parts);
}

static void require_one_apply(textparts_state_t *state, size_t cap, const textparts_part_t *p) {
    textparts_state_t before = *state;
    textparts_rc_t rc;
    memcpy(g_dst_before, g_dst, sizeof g_dst);
    rc = textparts_apply(state, g_dst, cap, p);
    if (rc == TEXTPARTS_REFUSED) {
        require(memcmp(&before, state, sizeof before) == 0);
        require(memcmp(g_dst_before, g_dst, sizeof g_dst) == 0);
        return;
    }
    require(rc == TEXTPARTS_MORE || rc == TEXTPARTS_COMPLETE);
    require_accepted_shape(state, cap, p, rc);
    if (rc == TEXTPARTS_COMPLETE) {
        require_completed_text_is_valid(state);
    }
}

static void require_part_sequence_is_safe(const uint8_t *data, size_t size) {
    textparts_state_t state = {0, 0, 0};
    textparts_part_t p;
    size_t cap;
    size_t at;
    if (size == 0) {
        return;
    }
    cap = (size_t)data[0] * 53;
    cap = cap < sizeof g_dst ? cap : sizeof g_dst;
    memset(g_dst, 0, sizeof g_dst);
    for (at = 1; at + sizeof p <= size; at += sizeof p) {
        memcpy(&p, data + at, sizeof p);
        require_one_apply(&state, cap, &p);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > MAX_INPUT) {
        return 0;
    }
    require_text_round_trips((core_str_t){(const char *)data, size});
    require_part_sequence_is_safe(data, size);
    return 0;
}
