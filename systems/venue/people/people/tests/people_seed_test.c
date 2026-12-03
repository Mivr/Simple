#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static bool known_run(uint32_t first_person, uint32_t count) {
    char email[32];
    for (uint32_t index = 0; index < count; index++) {
        (void)snprintf(email, sizeof email, "member%u@example.test", first_person + index);
        if (!people_bench_known(index, 0, first_person + index, email)) return false;
    }
    return true;
}

static bool start(uint64_t starts) {
    return evtest_kit_start(people_bench_kit(), starts, 7000) == EVTEST_OK;
}

static bool position(uint32_t next, uint8_t done) {
    const people_seed *seed = people_bench_seed();
    return seed != NULL && seed->next == next && seed->done == done;
}

static void t_start_seeds_the_directory_in_steps_of_64(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    CHECK_EQ_U64(test, people_bench_count(), PEOPLE_BATCH + 1u);
    CHECK(test, known_run(1, PEOPLE_BATCH));
    CHECK(test, people_bench_seed_next(PEOPLE_BATCH, PEOPLE_BATCH, 0));
    CHECK(test, position(PEOPLE_BATCH, 0));
}

static void t_the_resend_goes_on_at_the_next_tick(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), PEOPLE_BATCH + 1u);
    CHECK(test, known_run(PEOPLE_BATCH + 1u, PEOPLE_BATCH));
    CHECK(test, people_bench_seed_next(PEOPLE_BATCH, PEOPLE_CAP, 1));
}

static void t_the_resend_ends_with_done(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK(test, position(PEOPLE_CAP, 1));
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
    CHECK(test, position(PEOPLE_CAP, 1));
}

static void t_a_few_people_are_sent_by_the_start_alone(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(3);
    CHECK(test, start(2));
    CHECK_EQ_U64(test, people_bench_count(), 4);
    CHECK(test, known_run(1, 3));
    CHECK(test, people_bench_seed_next(3, 3, 1));
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
}

static void t_a_start_with_nobody_sends_only_the_position(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK(test, start(2));
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_seed_next(0, 0, 1));
    CHECK(test, position(0, 1));
}

static void t_a_start_during_a_resend_starts_it_again(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    CHECK(test, position(PEOPLE_BATCH, 0));
    CHECK(test, start(3));
    CHECK_EQ_U64(test, people_bench_count(), PEOPLE_BATCH + 1u);
    CHECK(test, known_run(1, PEOPLE_BATCH));
    CHECK(test, position(PEOPLE_BATCH, 0));
}

static void t_a_refused_step_leaves_the_conversation_open(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK(test, start(2));
    people_bench_refusing(true);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_REFUSED);
    CHECK(test, position(PEOPLE_BATCH, 0));
    people_bench_refusing(false);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK(test, known_run(PEOPLE_BATCH + 1u, PEOPLE_BATCH));
    CHECK(test, position(PEOPLE_CAP, 1));
}

static void t_a_refused_start_leaves_the_first_batch_to_the_tick(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    people_bench_refusing(true);
    CHECK_EQ_I64(test, evtest_kit_start(people_bench_kit(), 2, 7000), EVTEST_REFUSED);
    CHECK(test, position(0, 0));
    people_bench_refusing(false);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK(test, known_run(1, PEOPLE_BATCH));
    CHECK(test, position(PEOPLE_BATCH, 0));
}

static void t_the_resend_skips_what_cannot_be_announced(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_U64(test, people_bench_person("Ana Example", "twin@example.com"), 1);
    CHECK_EQ_U64(test, people_bench_person("No Email", ""), 2);
    CHECK_EQ_U64(test, people_bench_person("Mira Example", "TWIN@example.com"), 3);
    CHECK_EQ_U64(test, people_bench_person("Old Example", "old@example.com"), 4);
    CHECK_EQ_U64(test, people_bench_person("Bad Example", "not-an-email"), 5);
    CHECK_EQ_U64(test, people_bench_person("Last Example", "last@example.com"), 6);
    people_bench_drop(4);
    CHECK(test, start(2));
    CHECK_EQ_U64(test, people_bench_count(), 3);
    CHECK(test, people_bench_known(0, 0, 1, "twin@example.com"));
    CHECK(test, people_bench_known(1, 0, 6, "last@example.com"));
    CHECK(test, people_bench_seed_next(2, 6, 1));
}

static void t_stored_seed_next_past_the_list_sends_nothing(ctest_t *test) {
    people_seed_next seed = {.next = UINT32_MAX, .done = 0};
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_SEED_NEXT, &seed, sizeof seed, NULL), EVTEST_OK);
    CHECK(test, position(UINT32_MAX, 0));
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_seed_next(0, PEOPLE_CAP, 1));
}

static void t_a_stored_next_just_past_the_list_sends_nothing(ctest_t *test) {
    people_seed_next seed = {.next = PEOPLE_CAP + 1u, .done = 0};
    CHECK(test, people_bench_open());
    people_bench_fill(10);
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_SEED_NEXT, &seed, sizeof seed, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_seed_next(0, 10, 1));
}

static void t_any_nonzero_done_ends_the_resend(ctest_t *test) {
    people_seed_next seed = {.next = 0, .done = 9};
    CHECK(test, people_bench_open());
    people_bench_fill(5);
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_SEED_NEXT, &seed, sizeof seed, NULL), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 0);
}

static void t_a_stored_count_past_the_list_sends_the_whole_list_once(ctest_t *test) {
    static venue_people_people state;
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    state = *people_bench_people();
    state.n_people = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(people_bench_kit(), "venue.people", &state, sizeof state), EVTEST_OK);
    CHECK(test, start(2));
    CHECK_EQ_U64(test, people_bench_count(), PEOPLE_BATCH + 1u);
    CHECK_EQ_I64(test, people_bench_tick(), EVTEST_OK);
    CHECK(test, known_run(PEOPLE_BATCH + 1u, PEOPLE_BATCH));
    CHECK(test, people_bench_seed_next(PEOPLE_BATCH, PEOPLE_CAP, 1));
}

CTEST_SUITE("people_seed",
            {"start_seeds_the_directory_in_steps_of_64", t_start_seeds_the_directory_in_steps_of_64},
            {"the_resend_goes_on_at_the_next_tick", t_the_resend_goes_on_at_the_next_tick},
            {"the_resend_ends_with_done", t_the_resend_ends_with_done},
            {"a_few_people_are_sent_by_the_start_alone", t_a_few_people_are_sent_by_the_start_alone},
            {"a_start_with_nobody_sends_only_the_position", t_a_start_with_nobody_sends_only_the_position},
            {"a_start_during_a_resend_starts_it_again", t_a_start_during_a_resend_starts_it_again},
            {"a_refused_step_leaves_the_conversation_open", t_a_refused_step_leaves_the_conversation_open},
            {"a_refused_start_leaves_the_first_batch_to_the_tick", t_a_refused_start_leaves_the_first_batch_to_the_tick},
            {"the_resend_skips_what_cannot_be_announced", t_the_resend_skips_what_cannot_be_announced},
            {"stored_seed_next_past_the_list_sends_nothing", t_stored_seed_next_past_the_list_sends_nothing},
            {"a_stored_next_just_past_the_list_sends_nothing", t_a_stored_next_just_past_the_list_sends_nothing},
            {"any_nonzero_done_ends_the_resend", t_any_nonzero_done_ends_the_resend},
            {"a_stored_count_past_the_list_sends_the_whole_list_once", t_a_stored_count_past_the_list_sends_the_whole_list_once})
