#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static venue_people_people before_list;
static venue_people_people preset;

static bool refused_for(uint32_t index, uint8_t tool, uint8_t reason) {
    bench_result result = {.tool = tool, .outcome = PEOPLE_OUTCOME_REFUSED, .reason = reason};
    return people_bench_answered(index, &result, NULL);
}

static void t_stored_fold_outside_the_array_changes_nothing_in_a_full_state(ctest_t *test) {
    people_added added = {.person = 129, .name_bytes = 3, .email_bytes = 0};
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP);
    before_list = *people_bench_people();
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_ADDED, &added, sizeof added, "Ana"), EVTEST_OK);
    added.person = UINT32_MAX;
    CHECK_EQ_I64(test, people_bench_fold(PEOPLE_ADDED, &added, sizeof added, "Ana"), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_people()->n_rejected, before_list.n_rejected + 2u);
    before_list.n_rejected += 2u;
    CHECK_EQ_MEM(test, people_bench_people(), sizeof before_list, &before_list, sizeof before_list);
    CHECK_EQ_I64(test, people_bench_update(129, "Ana", NULL, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, people_bench_answered(1, &(bench_result){.person = 129, .tool = PEOPLE_TOOL_UPDATE,
                                                         .outcome = PEOPLE_OUTCOME_REFUSED,
                                                         .reason = PEOPLE_REJECT_NO_PERSON, .name_given = 1}, NULL));
    CHECK_EQ_I64(test, people_bench_remove(129, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(0), PEOPLE_REJECTED);
}

static void t_add_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(3);
    preset = *people_bench_people();
    preset.n_people = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(people_bench_kit(), "venue.people", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_add("Late Example", "late@example.com", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 2);
    CHECK(test, refused_for(1, PEOPLE_TOOL_ADD, PEOPLE_REJECT_FULL));
    preset.n_people = PEOPLE_CAP + 1u;
    CHECK_EQ_I64(test, evtest_kit_preset(people_bench_kit(), "venue.people", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_add("Late Example", "late@example.com", false), EVTEST_OK);
    CHECK(test, refused_for(1, PEOPLE_TOOL_ADD, PEOPLE_REJECT_FULL));
}

static void t_a_stored_count_of_127_still_takes_the_128th(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(PEOPLE_CAP - 1u);
    CHECK_EQ_I64(test, people_bench_add("Last Example", "last@example.com", false), EVTEST_OK);
    CHECK(test, people_bench_added(0, PEOPLE_CAP, "Last Example", "last@example.com"));
}

static void t_a_caller_on_a_stored_count_past_the_limit_is_refused_full(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(3);
    preset = *people_bench_people();
    preset.n_people = UINT32_MAX;
    CHECK_EQ_I64(test, evtest_kit_preset(people_bench_kit(), "venue.people", &preset, sizeof preset), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "visitor", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_count(), 1);
    CHECK(test, people_bench_refused(0, "visitor@example.com", CALLER_FULL));
}

static void t_refold_gives_the_same_state(ctest_t *test) {
    static people_state seed_before;
    CHECK(test, people_bench_open());
    people_bench_fill(5);
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", true), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_update(2, "Second", "second@example.com", true), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_remove(3, true), EVTEST_OK);
    CHECK_EQ_I64(test, people_bench_ask("visitor@example.com", "visitor", true), EVTEST_OK);
    CHECK(test, evtest_kit_start(people_bench_kit(), 2, 7000) == EVTEST_OK);
    before_list = *people_bench_people();
    seed_before.seed = *people_bench_seed();
    CHECK_EQ_I64(test, evtest_kit_refold(people_bench_kit()), EVTEST_OK);
    CHECK_EQ_MEM(test, people_bench_people(), sizeof before_list, &before_list, sizeof before_list);
    CHECK_EQ_MEM(test, people_bench_seed(), sizeof seed_before.seed, &seed_before.seed, sizeof seed_before.seed);
}

static void t_every_request_ends_with_answered(ctest_t *test) {
    CHECK(test, people_bench_open());
    people_bench_fill(3);
    people_bench_drop(3);
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_add("", "", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_update(1, "New", NULL, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_update(3, NULL, "x@example.com", false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_update(1, "Member", NULL, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_remove(1, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_remove(3, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
    CHECK_EQ_I64(test, people_bench_remove(9, false), EVTEST_OK);
    CHECK_EQ_U64(test, people_bench_kind(people_bench_count() - 1u), PEOPLE_ANSWERED);
}

static void t_only_one_answer_is_given_to_a_request(ctest_t *test) {
    uint32_t answers = 0;
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", true), EVTEST_OK);
    for (uint32_t index = 0; index < people_bench_count(); index++) {
        if (people_bench_kind(index) == PEOPLE_ANSWERED) answers++;
    }
    CHECK_EQ_U64(test, answers, 1);
}

static void t_the_answer_copies_the_call_whole(ctest_t *test) {
    bench_result result = {.person = 1, .tool = PEOPLE_TOOL_ADD, .outcome = PEOPLE_OUTCOME_CHANGED};
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", false), EVTEST_OK);
    CHECK(test, people_bench_answered(1, &result, NULL));
    result.tool = PEOPLE_TOOL_UPDATE;
    CHECK(test, !people_bench_answered(1, &result, NULL));
}

static void t_a_step_of_one_request_leaves_the_kit_unspoiled(ctest_t *test) {
    CHECK(test, people_bench_open());
    CHECK_EQ_I64(test, people_bench_add("Ana Example", "ana@example.com", true), EVTEST_OK);
    CHECK(test, !evtest_kit_spoiled(people_bench_kit()));
    CHECK_EQ_U64(test, people_bench_people()->n_people, 1);
}

CTEST_SUITE("people_stored",
            {"stored_fold_outside_the_array_changes_nothing_in_a_full_state",
             t_stored_fold_outside_the_array_changes_nothing_in_a_full_state},
            {"add_on_a_stored_count_past_the_limit_is_refused_full",
             t_add_on_a_stored_count_past_the_limit_is_refused_full},
            {"a_stored_count_of_127_still_takes_the_128th", t_a_stored_count_of_127_still_takes_the_128th},
            {"a_caller_on_a_stored_count_past_the_limit_is_refused_full",
             t_a_caller_on_a_stored_count_past_the_limit_is_refused_full},
            {"refold_gives_the_same_state", t_refold_gives_the_same_state},
            {"every_request_ends_with_answered", t_every_request_ends_with_answered},
            {"only_one_answer_is_given_to_a_request", t_only_one_answer_is_given_to_a_request},
            {"the_answer_copies_the_call_whole", t_the_answer_copies_the_call_whole},
            {"a_step_of_one_request_leaves_the_kit_unspoiled", t_a_step_of_one_request_leaves_the_kit_unspoiled})
