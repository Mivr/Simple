#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

enum { PAGE_WORDS = EVSTEP_ZERO_PAGE / sizeof(uint64_t) };

static const uint64_t seal_salt = 0x6a09e667f3bcc909u;

uint64_t evstep_page_seal(uint64_t sum, uint64_t first_word) {
    return evstep_word_chain(evstep_word_chain(seal_salt, first_word), sum);
}

evstep_page *evstep_page_slot(const evstep_cache *cache, const unsigned char *bytes, uint64_t first_word) {
    uint64_t home = first_word / PAGE_WORDS;
    for (uint32_t probe = 0; probe < EVSTEP_PAGE_PROBES; probe++) {
        evstep_page *page = &cache->pages[(home + probe) % cache->count];
        if (page->source == bytes && page->first_word == first_word) return page;
        if (page->source == NULL) return page;
    }
    return NULL;
}

static bool page_holds(const evstep_page *page, const unsigned char *bytes, uint64_t first_word) {
    if (page->seal != evstep_page_seal(page->sum, first_word)) return false;
    return memcmp(page->copy, bytes, EVSTEP_ZERO_PAGE) == 0;
}

static uint64_t page_sum(const evstep_cache *cache, const unsigned char *bytes, uint64_t first_word) {
    evstep_page *page = evstep_page_slot(cache, bytes, first_word);
    if (page == NULL) return evstep_lifted_blocks(bytes, EVSTEP_ZERO_PAGE, first_word);
    if (page_holds(page, bytes, first_word)) return page->sum;
    memcpy(page->copy, bytes, EVSTEP_ZERO_PAGE);
    page->source = bytes;
    page->first_word = first_word;
    page->sum = evstep_lifted_blocks(bytes, EVSTEP_ZERO_PAGE, first_word);
    page->seal = evstep_page_seal(page->sum, first_word);
    return page->sum;
}

static uint32_t grid_start(uint32_t count, uint64_t first_word) {
    uint32_t into = first_word % PAGE_WORDS;
    uint32_t bytes = (PAGE_WORDS - into) % PAGE_WORDS * sizeof(uint64_t);
    return bytes < count ? bytes : count;
}

uint64_t evstep_cached_sum(const evstep_cache *cache, const unsigned char *bytes, uint32_t count, uint64_t first_word) {
    uint32_t index = grid_start(count, first_word);
    uint64_t sum = evstep_lifted_blocks(bytes, index, first_word);
    for (; count - index >= EVSTEP_ZERO_PAGE; index += EVSTEP_ZERO_PAGE) {
        if (evstep_zero(bytes + index, EVSTEP_ZERO_PAGE)) continue;
        sum += page_sum(cache, bytes + index, first_word + index / sizeof(uint64_t));
    }
    return sum + evstep_lifted_blocks(bytes + index, count - index, first_word + index / sizeof(uint64_t));
}
