#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

static uint64_t cover_sum(const evstep_work *work, const unsigned char *cover, uint32_t bytes, uint64_t first_word) {
    evstep_cache cache = {work->engine->pages, work->engine->page_count};
    if (bytes == 0) return 0;
    if (cache.pages == NULL || cache.count == 0) return evstep_lifted_sum(cover, bytes, first_word);
    return evstep_cached_sum(&cache, cover, bytes, first_word);
}

static uint64_t watch_sum(const evstep_work *work, const evstep_watch *watch) {
    return cover_sum(work, watch->state, watch->bytes, watch->first_word);
}

void evstep_watch_open(evstep_work *work) {
    evstep_watching *watching = work->engine->watching;
    work->guard.watching = watching;
    if (watching == NULL) return;
    watching->count = 0;
    if (!watching->known) watching->expected = evstep_states_total(work);
    watching->known = false;
}

bool evstep_watch_step_holds(const evstep_work *work) {
    return evstep_states_total(work) == work->guard.watching->expected;
}

static bool overlaps(const evstep_watch *watch, const unsigned char *cover, uint32_t bytes) {
    uintptr_t first = (uintptr_t)watch->state;
    uintptr_t other = (uintptr_t)cover;
    return first < other + bytes && other < first + watch->bytes;
}

static bool watches_hold(const evstep_work *work, const unsigned char *cover, uint32_t bytes) {
    const evstep_watching *watching = work->guard.watching;
    for (uint32_t index = 0; index < watching->count; index++) {
        const evstep_watch *watch = &watching->watches[index];
        if (overlaps(watch, cover, bytes)) continue;
        if (watch_sum(work, watch) != watch->sum) return false;
    }
    return true;
}

bool evstep_watch_turn_holds(const evstep_work *work) {
    return watches_hold(work, NULL, 0);
}

static void keep_edges(evstep_slice *slice) {
    uint32_t head = (uint32_t)(slice->state - slice->cover);
    uint32_t tail_at = head + slice->bytes;
    memcpy(slice->edges, slice->cover, head);
    memcpy(slice->edges + EVSTEP_WORD_BYTES, slice->cover + tail_at, slice->cover_bytes - tail_at);
}

static bool edges_hold(const evstep_slice *slice) {
    uint32_t head = (uint32_t)(slice->state - slice->cover);
    uint32_t tail_at = head + slice->bytes;
    if (memcmp(slice->edges, slice->cover, head) != 0) return false;
    return memcmp(slice->edges + EVSTEP_WORD_BYTES, slice->cover + tail_at, slice->cover_bytes - tail_at) == 0;
}

static evstep_watch cover_of(const evstep_work *work, uint16_t number, const unsigned char *state, uint32_t bytes) {
    const evplan_instance *instance = evplan_instance_at(work->plan, work->system, number);
    const unsigned char *start = (const unsigned char *)instance->state;
    uint32_t state_bytes = instance->module->state_bytes;
    uint32_t offset = (uint32_t)(state - start);
    uint32_t first = offset / EVSTEP_WORD_BYTES * EVSTEP_WORD_BYTES;
    uint64_t rounded = ((uint64_t)offset + bytes + EVSTEP_WORD_BYTES - 1u) / EVSTEP_WORD_BYTES * EVSTEP_WORD_BYTES;
    uint32_t last = rounded < state_bytes ? (uint32_t)rounded : state_bytes;
    uint64_t base = evstep_state_words_before(work->plan, work->system, number);
    return (evstep_watch){.state = start + first, .bytes = last - first, .first_word = base + first / EVSTEP_WORD_BYTES,
                          .sum = 0};
}

static bool watched(const evstep_watching *watching, const evstep_watch *cover) {
    for (uint32_t index = 0; index < watching->count; index++) {
        const evstep_watch *watch = &watching->watches[index];
        if (watch->state == cover->state && watch->bytes == cover->bytes) return true;
    }
    return false;
}

static void watch_cover(evstep_work *work, const evstep_watch *cover) {
    evstep_watching *watching = work->guard.watching;
    if (watched(watching, cover) || watching->count >= EVSTEP_WATCHES) return;
    watching->watches[watching->count] = *cover;
    watching->watches[watching->count].sum = watch_sum(work, cover);
    watching->count++;
}

void evstep_watch_target(evstep_work *work, uint16_t number, const unsigned char *state, uint32_t bytes) {
    evstep_watch cover = cover_of(work, number, state, bytes);
    watch_cover(work, &cover);
}

void evstep_watch_fold_before(evstep_work *work, uint16_t number, const unsigned char *state, uint32_t bytes) {
    evstep_slice *slice = &work->guard.watching->slice;
    evstep_watch cover = cover_of(work, number, state, bytes);
    slice->state = state;
    slice->bytes = bytes;
    slice->cover = cover.state;
    slice->cover_bytes = cover.bytes;
    slice->first_word = cover.first_word;
    slice->before = watch_sum(work, &cover);
    keep_edges(slice);
}

static void refresh_overlapping(evstep_work *work, const evstep_slice *slice) {
    evstep_watching *watching = work->guard.watching;
    for (uint32_t index = 0; index < watching->count; index++) {
        evstep_watch *watch = &watching->watches[index];
        if (overlaps(watch, slice->cover, slice->cover_bytes)) watch->sum = watch_sum(work, watch);
    }
}

bool evstep_watch_fold_holds(evstep_work *work) {
    evstep_watching *watching = work->guard.watching;
    const evstep_slice *slice = &watching->slice;
    evstep_watch cover = {.state = slice->cover, .bytes = slice->cover_bytes, .first_word = slice->first_word,
                          .sum = 0};
    uint64_t after;
    if (!edges_hold(slice) || !watches_hold(work, slice->cover, slice->cover_bytes)) return false;
    after = watch_sum(work, &cover);
    watching->expected += after - slice->before;
    refresh_overlapping(work, slice);
    watch_cover(work, &cover);
    return true;
}
