/* sel: memoized selectors by version stamps (see sel.h). A selector is initialised iff in_ is not NULL. */
#include "lib/rt/sel/sel.h"

#include <stddef.h>

static bool sel_ready(const sel_t *s) {
    return s != NULL && s->in_ != NULL;
}

bool sel_init(sel_t *s, const uint32_t *const *inputs, uint8_t n) {
    if (s == NULL || inputs == NULL || n == 0 || n > SEL_MAX_IN) {
        return false;
    }
    for (uint8_t i = 0; i < n; i++) {
        if (inputs[i] == NULL) {
            return false;
        }
    }
    sel_t fresh = {0};
    fresh.in_ = inputs;
    fresh.n_ = n;
    fresh.fresh_ = true;
    *s = fresh;
    return true;
}

bool sel_dirty(const sel_t *s) {
    if (!sel_ready(s) || s->fresh_) {
        return true;
    }
    for (uint8_t i = 0; i < s->n_; i++) {
        if (*s->in_[i] != s->seen_[i]) {
            return true;
        }
    }
    return false;
}

void sel_mark(sel_t *s) {
    if (!sel_ready(s)) {
        return;
    }
    for (uint8_t i = 0; i < s->n_; i++) {
        s->seen_[i] = *s->in_[i];
    }
    s->fresh_ = false;
    s->ver_++;
}

uint32_t sel_version(const sel_t *s) {
    return sel_ready(s) ? s->ver_ : 0;
}

const uint32_t *sel_stamp(const sel_t *s) {
    return sel_ready(s) ? &s->ver_ : NULL;
}
