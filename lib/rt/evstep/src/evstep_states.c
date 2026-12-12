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

static uint64_t part_sum(const evstep_tally *tally, const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    if (!tally->lifted) return evstep_word_sum(bytes, count, first_word);
    if (tally->cache.pages == NULL || tally->cache.count == 0) return evstep_lifted_sum(bytes, count, first_word);
    return evstep_cached_sum(&tally->cache, bytes, count, first_word);
}

static uint64_t part_term(const evstep_tally *tally, uint64_t word, uint64_t position) {
    return tally->lifted ? evstep_lifted_term(word, position) : evstep_word_term(word, position);
}

static void edge_word(evstep_tally *tally, const owned_span *span, uint32_t index) {
    uint64_t whole;
    uint64_t masked;
    uint64_t masked_term;
    if (split_word(span, index, &whole, &masked)) {
        tally->owned_terms += part_term(tally, whole, tally->words + index);
        return;
    }
    masked_term = part_term(tally, masked, tally->words + index);
    tally->kept += masked_term;
    tally->owned_terms += part_term(tally, whole, tally->words + index) - masked_term;
}

static void owned_state(evstep_tally *tally, const owned_span *span) {
    uint32_t low = span->first_word;
    uint32_t high = span->last_word;
    uint64_t after = ((uint64_t)high + 1u) * WORD_BYTES;
    if (tally->whole) tally->kept += part_sum(tally, span->state, low * WORD_BYTES, tally->words);
    if (tally->whole && after < span->bytes) {
        tally->kept += part_sum(tally, span->state + after, span->bytes - (uint32_t)after, tally->words + high + 1u);
    }
    if (high > low + 1u) {
        tally->owned_terms += part_sum(tally, span->state + (low + 1u) * WORD_BYTES, (high - low - 1u) * WORD_BYTES,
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
        tally->kept += part_sum(tally, state, bytes, tally->words);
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

uint64_t evstep_states_total(const evstep_work *work) {
    evstep_tally tally = {.owned = NULL, .owned_bytes = 0, .whole = true, .kept = 0, .owned_terms = 0, .words = 0,
                          .bytes = 0, .lifted = true, .cache = {work->engine->pages, work->engine->page_count}};
    evstep_states_tally(work->plan, &tally);
    return tally.kept;
}

static uint64_t state_words(const evplan_instance *instance) {
    const ev_module *module = instance == NULL ? NULL : instance->module;
    if (module == NULL || instance->state == NULL || module->state_bytes == 0) return 0;
    return ((uint64_t)module->state_bytes + WORD_BYTES - 1u) / WORD_BYTES;
}

static uint64_t system_words(const evplan *plan, uint16_t system, uint16_t below) {
    uint64_t words = 0;
    for (uint16_t number = 0; number < below; number++) words += state_words(evplan_instance_at(plan, system, number));
    return words;
}

uint64_t evstep_state_words_before(const evplan *plan, uint16_t system, uint16_t number) {
    uint64_t words = 0;
    for (uint16_t earlier = 0; earlier < system; earlier++) {
        words += system_words(plan, earlier, evplan_instance_count(plan, earlier));
    }
    return words + system_words(plan, system, number);
}
