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

static uint32_t unseen_end(const evstep_watching *watching, const evstep_area *area) {
    if (watching == NULL || watching->zero_bytes != area->bytes || watching->zero_cap != area->cap) return area->cap;
    return area->used <= watching->zero_from ? watching->zero_from : area->cap;
}

bool evstep_area_unseen_clear(const evstep_watching *watching, const evstep_area *area) {
    return evstep_zero(area->bytes + area->used, (uint64_t)unseen_end(watching, area) - area->used);
}

void evstep_watch_open(evstep_work *work) {
    evstep_watching *watching = work->engine->watching;
    work->guard.watching = watching;
    if (watching == NULL) return;
    watching->count = 0;
    if (!watching->known) watching->expected = evstep_states_total(work);
    watching->known = false;
    watching->zero_bytes = NULL;
}

void evstep_watch_close(const evstep_work *work) {
    evstep_watching *watching = work->guard.watching;
    bool clean = work->fault.reason == EV_REFUSED_NONE;
    if (watching == NULL) return;
    watching->known = clean;
    watching->zero_bytes = clean ? work->area->bytes : NULL;
    watching->zero_cap = work->area->cap;
    watching->zero_from = work->end;
}

bool evstep_watch_step_holds(const evstep_work *work) {
    return evstep_states_total(work) == work->guard.watching->expected;
}

static uint64_t words_of(const evstep_watch *watch) {
    return ((uint64_t)watch->bytes + EVSTEP_WORD_BYTES - 1u) / EVSTEP_WORD_BYTES;
}

static bool overlaps(const evstep_watch *watch, const evstep_watch *other) {
    if (other == NULL) return false;
    return watch->first_word < other->first_word + words_of(other) &&
           other->first_word < watch->first_word + words_of(watch);
}

static bool watches_hold(const evstep_work *work, const evstep_watch *cover) {
    const evstep_watching *watching = work->guard.watching;
    for (uint32_t index = 0; index < watching->count; index++) {
        const evstep_watch *watch = &watching->watches[index];
        if (overlaps(watch, cover)) continue;
        if (watch_sum(work, watch) != watch->sum) return false;
    }
    return true;
}

bool evstep_watch_turn_holds(const evstep_work *work) {
    return watches_hold(work, NULL);
}

static void keep_edges(evstep_slice *slice) {
    const evstep_watch *cover = &slice->cover;
    uint32_t tail_at = slice->head + slice->bytes;
    memcpy(slice->edges, cover->state, slice->head);
    memcpy(slice->edges + EVSTEP_WORD_BYTES, cover->state + tail_at, cover->bytes - tail_at);
}

static bool edges_hold(const evstep_slice *slice) {
    const evstep_watch *cover = &slice->cover;
    uint32_t tail_at = slice->head + slice->bytes;
    if (memcmp(slice->edges, cover->state, slice->head) != 0) return false;
    return memcmp(slice->edges + EVSTEP_WORD_BYTES, cover->state + tail_at, cover->bytes - tail_at) == 0;
}

static uint32_t word_end(uint32_t end, uint32_t limit) {
    uint32_t rest = end % EVSTEP_WORD_BYTES;
    if (rest == 0) return end;
    return limit - end < EVSTEP_WORD_BYTES - rest ? limit : end + (EVSTEP_WORD_BYTES - rest);
}

static evstep_watch cover_of(const evstep_work *work, const evstep_target *target) {
    const evplan_instance *instance = evplan_instance_at(work->plan, work->system, target->number);
    uint32_t head = target->offset % EVSTEP_WORD_BYTES;
    uint32_t first = target->offset - head;
    uint32_t last = word_end(target->offset + target->bytes, instance->module->state_bytes);
    uint64_t base = evstep_state_words_before(work->plan, work->system, target->number);
    return (evstep_watch){.state = target->state - head, .bytes = last - first,
                          .first_word = base + first / EVSTEP_WORD_BYTES, .sum = 0};
}

static bool watched(const evstep_watching *watching, const evstep_watch *cover) {
    for (uint32_t index = 0; index < watching->count; index++) {
        const evstep_watch *watch = &watching->watches[index];
        if (watch->first_word == cover->first_word && watch->bytes == cover->bytes) return true;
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

void evstep_watch_target(evstep_work *work, const evstep_target *target) {
    evstep_watch cover = cover_of(work, target);
    watch_cover(work, &cover);
}

void evstep_watch_fold_before(evstep_work *work, const evstep_target *target) {
    evstep_slice *slice = &work->guard.watching->slice;
    slice->cover = cover_of(work, target);
    slice->head = target->offset % EVSTEP_WORD_BYTES;
    slice->bytes = target->bytes;
    slice->before = watch_sum(work, &slice->cover);
    keep_edges(slice);
}

static void refresh_overlapping(evstep_work *work, const evstep_watch *cover) {
    evstep_watching *watching = work->guard.watching;
    for (uint32_t index = 0; index < watching->count; index++) {
        evstep_watch *watch = &watching->watches[index];
        if (overlaps(watch, cover)) watch->sum = watch_sum(work, watch);
    }
}

bool evstep_watch_fold_holds(evstep_work *work) {
    evstep_watching *watching = work->guard.watching;
    const evstep_slice *slice = &watching->slice;
    uint64_t after;
    if (!edges_hold(slice) || !watches_hold(work, &slice->cover)) return false;
    after = watch_sum(work, &slice->cover);
    watching->expected += after - slice->before;
    refresh_overlapping(work, &slice->cover);
    watch_cover(work, &slice->cover);
    return true;
}
