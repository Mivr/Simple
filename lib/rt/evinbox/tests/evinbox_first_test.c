#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evinbox/tests/kit.h"

typedef struct combination {
    bool filled;
    bool link_ready;
    bool inbox_next;
    bool expected;
} combination;

static const combination COMBINATIONS[] = {
    {false, false, false, false}, {false, false, true, false}, {false, true, false, false},
    {false, true, true, false},   {true, false, false, true},  {true, false, true, true},
    {true, true, false, false},   {true, true, true, true},
};

static evinbox inbox;
static kit_storage *storage;

static void open_first(ctest_t *test) {
    kit_shape shape = {.inbox_bytes = 256, .inbox_inputs = 16, .text_max = 64};
    storage = kit_storage_open(256);
    CHECK(test, evinbox_kit_open(&inbox, storage, &shape));
}

static void t_first_for_each_combination_of_content_link_and_inbox_next(ctest_t *test) {
    open_first(test);
    for (size_t index = 0; index < sizeof COMBINATIONS / sizeof COMBINATIONS[0]; index++) {
        const combination *row = &COMBINATIONS[index];
        evinbox_clear(&inbox);
        if (row->filled) CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
        inbox.inbox_next = row->inbox_next;
        CHECK_EQ_I64(test, evinbox_first(&inbox, row->link_ready), row->expected);
    }
}

static void t_first_comes_first_after_init_and_after_clear(ctest_t *test) {
    open_first(test);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    CHECK(test, evinbox_first(&inbox, true));
    evinbox_take(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 2), EVINBOX_OK);
    CHECK(test, !evinbox_first(&inbox, true));
    evinbox_clear(&inbox);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 3), EVINBOX_OK);
    CHECK(test, evinbox_first(&inbox, true));
}

static void t_first_is_false_for_null_and_for_an_empty_inbox(ctest_t *test) {
    open_first(test);
    CHECK(test, !evinbox_first(NULL, false));
    CHECK(test, !evinbox_first(NULL, true));
    CHECK(test, !evinbox_first(&inbox, false));
    CHECK(test, !evinbox_first(&inbox, true));
}

static void t_take_makes_the_link_go_next_and_link_taken_gives_the_turn_back(ctest_t *test) {
    open_first(test);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 1), EVINBOX_OK);
    CHECK_EQ_I64(test, kit_push_tick(&inbox, 2), EVINBOX_OK);
    evinbox_take(&inbox);
    CHECK(test, !inbox.inbox_next);
    CHECK(test, !evinbox_first(&inbox, true));
    CHECK(test, evinbox_first(&inbox, false));
    evinbox_link_taken(&inbox);
    CHECK(test, inbox.inbox_next);
    CHECK(test, evinbox_first(&inbox, true));
    evinbox_link_taken(NULL);
}

static void t_the_turns_alternate_over_a_sequence_of_takes(ctest_t *test) {
    char order[16] = {0};
    size_t used = 0;
    open_first(test);
    for (uint32_t value = 0; value < 4; value++) CHECK_EQ_I64(test, kit_push_tick(&inbox, value), EVINBOX_OK);
    while (used < 8) {
        bool inbox_turn = evinbox_first(&inbox, true);
        order[used++] = inbox_turn ? 'I' : 'L';
        if (inbox_turn) evinbox_take(&inbox);
        else evinbox_link_taken(&inbox);
    }
    CHECK_EQ_STR(test, order, "ILILILIL");
    CHECK_EQ_U64(test, evinbox_count(&inbox), 0);
}

static void t_an_idle_link_lets_the_inbox_drain_without_alternating(ctest_t *test) {
    open_first(test);
    for (uint32_t value = 0; value < 4; value++) CHECK_EQ_I64(test, kit_push_tick(&inbox, value), EVINBOX_OK);
    for (uint32_t taken = 0; taken < 4; taken++) {
        CHECK(test, evinbox_first(&inbox, false));
        evinbox_take(&inbox);
    }
    CHECK(test, !evinbox_first(&inbox, false));
}

CTEST_SUITE("evinbox_first",
            {"first_for_each_combination_of_content_link_and_inbox_next",
             t_first_for_each_combination_of_content_link_and_inbox_next},
            {"first_comes_first_after_init_and_after_clear", t_first_comes_first_after_init_and_after_clear},
            {"first_is_false_for_null_and_for_an_empty_inbox", t_first_is_false_for_null_and_for_an_empty_inbox},
            {"take_makes_the_link_go_next_and_link_taken_gives_the_turn_back",
             t_take_makes_the_link_go_next_and_link_taken_gives_the_turn_back},
            {"the_turns_alternate_over_a_sequence_of_takes", t_the_turns_alternate_over_a_sequence_of_takes},
            {"an_idle_link_lets_the_inbox_drain_without_alternating",
             t_an_idle_link_lets_the_inbox_drain_without_alternating})
