#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/src/evstep_internal.h"
#include "lib/rt/evstep/tests/bulk.h"

enum { ROOM_PAGES = 6, FEW_PAGES = 5, ROOM_TAIL = 13, FLIP_MASK = 0x24, STATE_BYTE = 100, COPY_BYTE = 777 };

static _Alignas(8) unsigned char room[ROOM_PAGES * EVSTEP_PAGE_BYTES + ROOM_TAIL];
static const _Alignas(8) unsigned char zeros[sizeof room];
static evstep_page few[FEW_PAGES];
static evstep_work cache_work;

static const uint64_t first_words[] = {0, 1, 511, 512, 700, (uint64_t)1 << 40, UINT64_MAX - 5000u};
static const uint32_t counts[] = {0, 7, EVSTEP_PAGE_BYTES - 8, EVSTEP_PAGE_BYTES, 2 * EVSTEP_PAGE_BYTES + 5, sizeof room};

static void fill_room(void) {
    for (uint32_t index = 0; index < sizeof room; index++) room[index] = index % 3u == 0 ? (unsigned char)(index * 29u + 5u) : 0;
    memset(few, 0, sizeof few);
}

static uint64_t expected(uint32_t count, uint64_t first_word) {
    return evstep_word_sum(room, count, first_word) - evstep_word_sum(zeros, count, first_word);
}

static uint64_t cached(uint32_t count, uint64_t first_word) {
    evstep_cache cache = {.pages = few, .count = FEW_PAGES};
    return evstep_cached_sum(&cache, room, count, first_word);
}

static uint32_t missed_sums(void) {
    uint32_t missed = 0;
    for (uint32_t first = 0; first < sizeof first_words / sizeof first_words[0]; first++) {
        for (uint32_t count = 0; count < sizeof counts / sizeof counts[0]; count++) {
            uint64_t want = expected(counts[count], first_words[first]);
            memset(few, 0, sizeof few);
            if (cached(counts[count], first_words[first]) != want) missed++;
            if (cached(counts[count], first_words[first]) != want) missed++;
        }
    }
    return missed;
}

static void t_a_cached_sum_is_the_lifted_sum_at_every_grid_offset(ctest_t *test) {
    fill_room();
    CHECK_EQ_U64(test, missed_sums(), 0);
    memset(room, 0, sizeof room);
    CHECK_EQ_U64(test, missed_sums(), 0);
    CHECK(test, few[0].source == NULL);
}

static void t_a_page_one_past_the_capacity_is_summed_uncached(ctest_t *test) {
    uint32_t count = (FEW_PAGES + 1u) * EVSTEP_PAGE_BYTES;
    fill_room();
    CHECK_EQ_U64(test, cached(count, 0), expected(count, 0));
    for (uint32_t index = 0; index < FEW_PAGES; index++) CHECK(test, few[index].source == room + index * EVSTEP_PAGE_BYTES);
    room[FEW_PAGES * EVSTEP_PAGE_BYTES + 9u] ^= FLIP_MASK;
    CHECK_EQ_U64(test, cached(count, 0), expected(count, 0));
    for (uint32_t index = 0; index < FEW_PAGES; index++) CHECK(test, few[index].source == room + index * EVSTEP_PAGE_BYTES);
    room[EVSTEP_PAGE_BYTES + 9u] ^= FLIP_MASK;
    CHECK_EQ_U64(test, cached(count, 0), expected(count, 0));
}

static void t_a_page_is_cached_on_the_grid_of_its_position(ctest_t *test) {
    fill_room();
    CHECK_EQ_U64(test, cached(sizeof room, 700), expected(sizeof room, 700));
    for (uint32_t index = 0; index < FEW_PAGES; index++) {
        CHECK(test, few[index].source == NULL || few[index].first_word % (EVSTEP_PAGE_BYTES / 8u) == 0);
    }
    CHECK(test, few[2].source == room + (1024u - 700u) * 8u);
    CHECK_EQ_U64(test, cached(sizeof room, 700 + 512 * FEW_PAGES), expected(sizeof room, 700 + 512 * FEW_PAGES));
    CHECK_EQ_U64(test, few[2].first_word, 1024);
    CHECK_EQ_U64(test, cached(sizeof room, 700), expected(sizeof room, 700));
}

static void t_a_write_into_a_cached_sum_or_seal_is_recomputed(ctest_t *test) {
    uint64_t sum;
    fill_room();
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
    sum = few[2].sum;
    few[2].sum ^= FLIP_MASK;
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
    CHECK_EQ_U64(test, few[2].sum, sum);
    few[3].seal ^= FLIP_MASK;
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
    CHECK_EQ_U64(test, few[3].seal, evstep_page_seal(few[3].sum, few[3].first_word));
    CHECK(test, evstep_page_seal(sum, 0) != evstep_page_seal(sum ^ 1u, 0));
}

static void t_tags_moved_onto_an_equal_page_are_recomputed(ctest_t *test) {
    evstep_cache cache = {.pages = few, .count = FEW_PAGES};
    const unsigned char *twin = room + EVSTEP_PAGE_BYTES;
    uint64_t moved = FEW_PAGES * (EVSTEP_PAGE_BYTES / 8u);
    fill_room();
    memcpy(room + EVSTEP_PAGE_BYTES, room, EVSTEP_PAGE_BYTES);
    CHECK_EQ_U64(test, cached(EVSTEP_PAGE_BYTES, 0), expected(EVSTEP_PAGE_BYTES, 0));
    few[0].source = twin;
    few[0].first_word = moved;
    CHECK_EQ_U64(test, evstep_cached_sum(&cache, twin, EVSTEP_PAGE_BYTES, moved), evstep_lifted_sum(twin, EVSTEP_PAGE_BYTES, moved));
    CHECK(test, evstep_page_seal(few[0].sum, 0) != evstep_page_seal(few[0].sum, moved));
}

static void t_a_write_into_a_cached_copy_or_tag_is_recomputed(ctest_t *test) {
    fill_room();
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
    few[1].copy[COPY_BYTE] ^= FLIP_MASK;
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
    CHECK_EQ_U64(test, few[1].copy[COPY_BYTE], room[EVSTEP_PAGE_BYTES + COPY_BYTE]);
    few[4].first_word ^= 1u;
    few[0].source = room + 8;
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
    room[9] ^= FLIP_MASK;
    CHECK_EQ_U64(test, cached(sizeof room, 0), expected(sizeof room, 0));
}

static evstep_page *page_of(lab_kit *kit, const bulk_state *state) {
    for (uint32_t index = 0; index < KIT_PAGES; index++) {
        const unsigned char *source = kit->pages[index].source;
        if (source != NULL && source >= state->bytes && source < state->bytes + state->count) return &kit->pages[index];
    }
    return NULL;
}

static lab_kit *open_cached(uint32_t pages) {
    lab_kit *kit = bulk_open(&bulk_small);
    bulk_prepare(kit, 41);
    kit->engine.page_count = pages;
    evstep_begin(&cache_work, &kit->engine, &kit->area, 0);
    evstep_guard_open(&cache_work, 0, NULL, 0);
    evstep_guard_before(&cache_work);
    return kit;
}

static ev_refusal state_written(uint32_t pages, unsigned char mask) {
    const bulk_state *keep = &bulk_small.states[BULK_KEEP_STATE];
    (void)open_cached(pages);
    keep->bytes[STATE_BYTE] ^= mask;
    return evstep_guard_after(&cache_work);
}

static void t_a_guard_with_a_cache_refuses_as_one_without(ctest_t *test) {
    CHECK_EQ_I64(test, state_written(0, FLIP_MASK), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, state_written(KIT_PAGES, FLIP_MASK), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, state_written(0, 0), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, state_written(KIT_PAGES, 0), EV_REFUSED_NONE);
    CHECK(test, page_of(open_cached(KIT_PAGES), &bulk_small.states[BULK_KEEP_STATE]) != NULL);
    CHECK(test, page_of(open_cached(0), &bulk_small.states[BULK_KEEP_STATE]) == NULL);
    open_cached(KIT_PAGES)->engine.pages = NULL;
    CHECK_EQ_I64(test, evstep_guard_after(&cache_work), EV_REFUSED_NONE);
}

static ev_refusal cache_written(unsigned char state_mask, bool sum, bool copy) {
    const bulk_state *keep = &bulk_small.states[BULK_KEEP_STATE];
    lab_kit *kit = open_cached(KIT_PAGES);
    evstep_page *page = page_of(kit, keep);
    unsigned char *place;
    if (page == NULL) return EV_REFUSED_INVALID_EMIT;
    place = keep->bytes + (page->source - keep->bytes) + STATE_BYTE;
    *place ^= state_mask;
    if (sum) page->sum ^= FLIP_MASK;
    if (copy) page->copy[STATE_BYTE] ^= FLIP_MASK;
    return evstep_guard_after(&cache_work);
}

static void t_a_write_into_the_cache_during_a_call_changes_no_outcome(ctest_t *test) {
    CHECK_EQ_I64(test, cache_written(0, true, false), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, cache_written(FLIP_MASK, true, false), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, cache_written(0, false, true), EV_REFUSED_NONE);
    CHECK_EQ_I64(test, cache_written(FLIP_MASK >> 1, false, true), EV_REFUSED_STATE_CHANGED);
}

static void t_a_page_and_its_copy_written_alike_is_the_named_gap(ctest_t *test) {
    CHECK_EQ_I64(test, state_written(0, FLIP_MASK), EV_REFUSED_STATE_CHANGED);
    CHECK_EQ_I64(test, cache_written(FLIP_MASK, false, true), EV_REFUSED_NONE);
}

CTEST_SUITE("evstep_cache",
            {"a_cached_sum_is_the_lifted_sum_at_every_grid_offset", t_a_cached_sum_is_the_lifted_sum_at_every_grid_offset},
            {"a_page_one_past_the_capacity_is_summed_uncached", t_a_page_one_past_the_capacity_is_summed_uncached},
            {"a_page_is_cached_on_the_grid_of_its_position", t_a_page_is_cached_on_the_grid_of_its_position},
            {"a_write_into_a_cached_sum_or_seal_is_recomputed", t_a_write_into_a_cached_sum_or_seal_is_recomputed},
            {"a_write_into_a_cached_copy_or_tag_is_recomputed", t_a_write_into_a_cached_copy_or_tag_is_recomputed},
            {"tags_moved_onto_an_equal_page_are_recomputed", t_tags_moved_onto_an_equal_page_are_recomputed},
            {"a_guard_with_a_cache_refuses_as_one_without", t_a_guard_with_a_cache_refuses_as_one_without},
            {"a_write_into_the_cache_during_a_call_changes_no_outcome",
             t_a_write_into_the_cache_during_a_call_changes_no_outcome},
            {"a_page_and_its_copy_written_alike_is_the_named_gap", t_a_page_and_its_copy_written_alike_is_the_named_gap})
