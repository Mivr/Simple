#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

enum { CAP = 1024, LIMIT = 24 };

typedef struct model {
    uint32_t text[LIMIT];
    unsigned char letter[LIMIT];
    uint32_t head;
    uint32_t count;
} model;

static evinbox inbox;
static kit_storage *storage;
static model queue;
static uint64_t seed;

static void open_fifo(ctest_t *test) {
    kit_shape shape = {.inbox_bytes = CAP, .inbox_inputs = LIMIT, .text_max = 64};
    storage = kit_storage_open(CAP);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
    memset(&queue, 0, sizeof queue);
    seed = 12345;
}

static uint32_t next_random(uint32_t bound) {
    seed = seed * 6364136223846793005ULL + 1442695040888963407ULL;
    return (uint32_t)(seed >> 33) % bound;
}

static void model_push(uint32_t text, unsigned char letter) {
    uint32_t slot = (queue.head + queue.count) % LIMIT;
    queue.text[slot] = text;
    queue.letter[slot] = letter;
    queue.count++;
}

static void model_take(void) {
    queue.head = (queue.head + 1) % LIMIT;
    queue.count--;
}

static void agree(ctest_t *test) {
    CHECK_EQ_U64(test, evinbox_count(&inbox), queue.count);
    if (queue.count == 0) return;
    CHECK(test, kit_front_is_note(&inbox, queue.text[queue.head], queue.letter[queue.head]));
}

static void step_push(ctest_t *test, uint32_t index) {
    uint32_t text = next_random(65);
    unsigned char letter = (unsigned char)('a' + index % 26);
    evinbox_rc result = kit_push_note(&inbox, text, letter);
    CHECK(test, result == EVINBOX_OK || result == EVINBOX_FULL);
    if (result == EVINBOX_OK) model_push(text, letter);
    if (queue.count == 0) CHECK_EQ_I64(test, result, EVINBOX_OK);
}

static void t_first_in_first_out_over_many_pushes_and_takes_interleaved(ctest_t *test) {
    open_fifo(test);
    for (uint32_t index = 0; index < 6000; index++) {
        step_push(test, index);
        agree(test);
        if (queue.count > 0 && next_random(3) == 0) {
            evinbox_take(&inbox);
            model_take();
            agree(test);
        }
    }
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
}

static void t_a_drained_inbox_is_all_zero_again(ctest_t *test) {
    open_fifo(test);
    for (uint32_t index = 0; index < 200; index++) step_push(test, index);
    while (queue.count > 0) {
        evinbox_take(&inbox);
        model_take();
        agree(test);
    }
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
    CHECK_EQ_U64(test, inbox.first, 0);
    CHECK_EQ_U64(test, inbox.end, 0);
}

static void t_peek_returns_the_oldest_and_leaves_it_in_place(ctest_t *test) {
    evinbox_entry first;
    evinbox_entry second;
    open_fifo(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 3, 'p'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 4), EVINBOX_OK);
    CHECK(test, evinbox_peek(&inbox, &first));
    CHECK(test, evinbox_peek(&inbox, &second));
    CHECK_EQ_U64(test, first.kind, KIT_NOTE);
    CHECK_EQ_U64(test, first.len, KIT_NOTE_FIXED + 3);
    CHECK(test, first.payload == second.payload);
    CHECK(test, first.payload == storage->bytes + 8);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 2);
}

static void t_peek_is_false_when_empty_and_for_null_arguments(ctest_t *test) {
    evinbox_entry entry = {.kind = 77, .len = 78, .payload = NULL};
    open_fifo(test);
    CHECK(test, !evinbox_peek(&inbox, &entry));
    CHECK_EQ_U64(test, entry.kind, 77);
    CHECK_EQ_U64(test, entry.len, 78);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    CHECK(test, !evinbox_peek(&inbox, NULL));
    CHECK(test, !evinbox_peek(NULL, &entry));
}

static void t_take_zeroes_the_bytes_of_the_taken_entry_and_only_those(ctest_t *test) {
    open_fifo(test);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 20, 'q'), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_note(&inbox, 9, 'r'), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, 8 + 32));
    CHECK(test, kit_front_is_note(&inbox, 9, 'r'));
    CHECK_EQ_U64(test, inbox.first, 40);
    CHECK_EQ_U64(test, evinbox_count(&inbox), 1);
}

static void t_take_on_an_empty_inbox_and_on_null_changes_nothing(ctest_t *test) {
    open_fifo(test);
    kit_snapshot(&inbox);
    evinbox_take(&inbox);
    evinbox_take(NULL);
    CHECK(test, kit_unchanged(&inbox));
    CHECK(test, inbox.inbox_next);
}

static void t_clear_zeroes_every_byte_and_empties_the_inbox(ctest_t *test) {
    open_fifo(test);
    for (uint32_t index = 0; index < 12; index++) CHECK_EQ_I64(test, kit_push_note(&inbox, 40, 'z'), EVINBOX_OK);
    evinbox_take(&inbox);
    evinbox_clear(&inbox);
    CHECK(test, evinbox_kit_all_zero(storage->bytes, CAP));
    CHECK(test, evinbox_kit_guards_hold(storage, CAP));
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
    CHECK_EQ_U64(test, inbox.first, 0);
    CHECK_EQ_U64(test, inbox.end, 0);
    CHECK(test, inbox.inbox_next);
    evinbox_clear(&inbox);
    evinbox_clear(NULL);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
}

static void t_count_follows_pushes_and_takes_and_is_zero_for_null(ctest_t *test) {
    open_fifo(test);
    CHECK_EQ_U64(test, evinbox_count(NULL), 0);
    for (uint32_t index = 1; index <= 5; index++) {
        CHECK_EQ_I64(test, kit_push_tick(&inbox, index), EVINBOX_OK);
        CHECK_EQ_U64(test, evinbox_count(&inbox), index);
    }
    for (uint32_t index = 4; index > 0; index--) {
        evinbox_take(&inbox);
        CHECK_EQ_U64(test, evinbox_count(&inbox), index);
    }
}

CTEST_SUITE("evinbox_fifo",
            {"first_in_first_out_over_many_pushes_and_takes_interleaved",
             t_first_in_first_out_over_many_pushes_and_takes_interleaved},
            {"a_drained_inbox_is_all_zero_again", t_a_drained_inbox_is_all_zero_again},
            {"peek_returns_the_oldest_and_leaves_it_in_place", t_peek_returns_the_oldest_and_leaves_it_in_place},
            {"peek_is_false_when_empty_and_for_null_arguments", t_peek_is_false_when_empty_and_for_null_arguments},
            {"take_zeroes_the_bytes_of_the_taken_entry_and_only_those",
             t_take_zeroes_the_bytes_of_the_taken_entry_and_only_those},
            {"take_on_an_empty_inbox_and_on_null_changes_nothing", t_take_on_an_empty_inbox_and_on_null_changes_nothing},
            {"clear_zeroes_every_byte_and_empties_the_inbox", t_clear_zeroes_every_byte_and_empties_the_inbox},
            {"count_follows_pushes_and_takes_and_is_zero_for_null", t_count_follows_pushes_and_takes_and_is_zero_for_null})
