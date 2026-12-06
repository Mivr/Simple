#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

enum { WORD_BYTES = sizeof(uint64_t) };

typedef struct owned_span {
    const unsigned char *state;
    uint32_t bytes;
    uint32_t first;
    uint32_t last;
    uint32_t first_word;
    uint32_t last_word;
} owned_span;

static bool span_of(const evstep_tally *tally, const unsigned char *state, uint32_t bytes, owned_span *span) {
    uintptr_t start = (uintptr_t)state;
    uintptr_t owned = (uintptr_t)tally->owned;
    if (tally->owned == NULL || owned < start || owned - start >= bytes) return false;
    span->state = state;
    span->bytes = bytes;
    span->first = (uint32_t)(owned - start);
    span->last = bytes - span->first < tally->owned_bytes ? bytes : span->first + tally->owned_bytes;
    span->first_word = span->first / WORD_BYTES;
    span->last_word = (span->last - 1u) / WORD_BYTES;
    return span->last > span->first;
}

static bool split_word(const owned_span *span, uint32_t index, uint64_t *whole, uint64_t *masked) {
    unsigned char image[WORD_BYTES] = {0};
    uint32_t offset = index * WORD_BYTES;
    uint32_t count = span->bytes - offset < WORD_BYTES ? span->bytes - offset : WORD_BYTES;
    uint32_t from = span->first > offset ? span->first - offset : 0;
    uint32_t upto = span->last - offset < count ? span->last - offset : count;
    memcpy(image, span->state + offset, count);
    memcpy(whole, image, sizeof *whole);
    memset(image + from, 0, upto - from);
    memcpy(masked, image, sizeof *masked);
    return from == 0 && upto == count;
}

static void edge_word(evstep_tally *tally, const owned_span *span, uint32_t index) {
    uint64_t whole;
    uint64_t masked;
    uint64_t masked_term;
    if (split_word(span, index, &whole, &masked)) {
        tally->owned_terms += evstep_word_term(whole, tally->words + index);
        return;
    }
    masked_term = evstep_word_term(masked, tally->words + index);
    tally->kept += masked_term;
    tally->owned_terms += evstep_word_term(whole, tally->words + index) - masked_term;
}

static void owned_state(evstep_tally *tally, const owned_span *span) {
    uint32_t low = span->first_word;
    uint32_t high = span->last_word;
    uint64_t after = ((uint64_t)high + 1u) * WORD_BYTES;
    if (tally->whole) tally->kept += evstep_word_sum(span->state, low * WORD_BYTES, tally->words);
    if (tally->whole && after < span->bytes) {
        tally->kept += evstep_word_sum(span->state + after, span->bytes - (uint32_t)after, tally->words + high + 1u);
    }
    if (high > low + 1u) {
        tally->owned_terms += evstep_word_sum(span->state + (low + 1u) * WORD_BYTES, (high - low - 1u) * WORD_BYTES,
                                              tally->words + low + 1u);
    }
    edge_word(tally, span, low);
    if (high != low) edge_word(tally, span, high);
}

void evstep_state_tally(evstep_tally *tally, const unsigned char *state, uint32_t bytes) {
    owned_span span;
    if (span_of(tally, state, bytes, &span)) {
        owned_state(tally, &span);
    } else if (tally->whole) {
        tally->kept += evstep_word_sum(state, bytes, tally->words);
    }
    tally->words += ((uint64_t)bytes + WORD_BYTES - 1u) / WORD_BYTES;
    tally->bytes += bytes;
}

static void system_tally(const evplan *plan, uint16_t system, evstep_tally *tally) {
    uint16_t count = evplan_instance_count(plan, system);
    for (uint16_t number = 0; number < count; number++) {
        const evplan_instance *instance = evplan_instance_at(plan, system, number);
        const ev_module *module = instance == NULL ? NULL : instance->module;
        if (module == NULL || instance->state == NULL || module->state_bytes == 0) continue;
        evstep_state_tally(tally, instance->state, module->state_bytes);
    }
}

void evstep_states_tally(const evplan *plan, evstep_tally *tally) {
    uint16_t systems = evplan_system_count(plan);
    for (uint16_t system = 0; system < systems; system++) system_tally(plan, system, tally);
}

uint64_t evstep_states_digest(const evplan *plan, const unsigned char *owned, uint32_t owned_bytes) {
    evstep_tally tally = {.owned = owned, .owned_bytes = owned_bytes, .whole = true, .kept = 0, .owned_terms = 0,
                          .words = 0, .bytes = 0};
    evstep_states_tally(plan, &tally);
    return evstep_word_close(tally.kept, tally.bytes);
}
