#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"
#include "systems/venue/people/people/tests/people_direct.h"

static venue_people_people list;
static people_seed seed;
static direct_sink sink;

static call_request good_call(void) {
    call_request call = {.starts = 1, .address = {.system = 1, .slot = 2}};
    call.ticket = (call_ticket){.conn = 9, .person = 1, .tool = 1, .caller = CALL_CALLER_PERSON};
    return call;
}

static void run(uint16_t kind, const void *payload, uint32_t payload_bytes, const char *tail) {
    direct_call call = {.kind = kind, .payload = payload, .payload_bytes = payload_bytes,
                        .tail = (const unsigned char *)tail, .tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail),
                        .people = &list, .seed = &seed};
    people_direct_run(&call, &sink);
}

static uint8_t answered_reason(uint32_t index) {
    return sink.bytes[index][offsetof(people_answered, reason)];
}

static bool broken_command(void) {
    return sink.commits == 2 && sink.kinds[0] == PEOPLE_REJECTED && sink.kinds[1] == PEOPLE_ANSWERED &&
           answered_reason(1) == PEOPLE_REJECT_BAD_COMMAND && sink.bytes[0][offsetof(people_rejected, reason)] == PEOPLE_REJECT_BAD_COMMAND;
}

static void t_an_add_whose_tail_is_not_its_parts_is_a_bad_command(ctest_t *test) {
    people_add add = {.call = good_call(), .name_bytes = 3, .email_bytes = 3};
    run(PEOPLE_ADD, &add, sizeof add, "Ana");
    CHECK(test, broken_command());
    run(PEOPLE_ADD, &add, sizeof add, "Anaana!");
    CHECK(test, broken_command());
    run(PEOPLE_ADD, &add, sizeof add, NULL);
    CHECK(test, broken_command());
}

static void t_an_add_with_a_part_past_64_bytes_is_a_bad_command(ctest_t *test) {
    people_add add = {.call = good_call(), .name_bytes = 65, .email_bytes = 0};
    char text[80];
    memset(text, 'a', sizeof text);
    text[65] = 0;
    run(PEOPLE_ADD, &add, sizeof add, text);
    CHECK(test, broken_command());
    add.name_bytes = 0;
    add.email_bytes = 65;
    run(PEOPLE_ADD, &add, sizeof add, text);
    CHECK(test, broken_command());
}

static void t_an_update_that_gives_nothing_is_a_bad_command(ctest_t *test) {
    people_update update = {.call = good_call(), .person = 1, .name_bytes = 0, .email_bytes = 0};
    run(PEOPLE_UPDATE, &update, sizeof update, NULL);
    CHECK(test, broken_command());
}

static void t_an_update_whose_tail_is_not_its_parts_is_a_bad_command(ctest_t *test) {
    people_update update = {.call = good_call(), .person = 1, .name_bytes = 2, .email_bytes = 2, .name_given = 1};
    run(PEOPLE_UPDATE, &update, sizeof update, "abc");
    CHECK(test, broken_command());
    update.name_bytes = 70;
    update.email_bytes = 0;
    run(PEOPLE_UPDATE, &update, sizeof update, NULL);
    CHECK(test, broken_command());
}

static void t_a_stored_given_flag_other_than_one_counts_as_given(ctest_t *test) {
    people_update update = {.call = good_call(), .person = 1, .name_bytes = 3, .name_given = 7};
    list.n_people = 1;
    list.person[0] = (venue_people_person){.number = 1, .active = 1, .name = "Old"};
    run(PEOPLE_UPDATE, &update, sizeof update, "New");
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, sink.kinds[0], PEOPLE_NAMED);
    CHECK_EQ_U64(test, sink.bytes[1][offsetof(people_answered, name_given)], 1);
}

static void t_a_call_out_of_range_is_dropped(ctest_t *test) {
    people_remove remove = {.call = good_call(), .person = 1};
    people_add add = {.call = good_call()};
    people_update update = {.call = good_call(), .person = 1, .name_given = 1};
    for (uint32_t variant = 0; variant < 7; variant++) {
        call_request call = good_call();
        if (variant == 0) call.ticket.tool = CALL_TOOL_MAX + 1;
        if (variant == 1) call.ticket.caller = 0;
        if (variant == 2) call.ticket.caller = CALL_CALLER_LOGGED + 1;
        if (variant == 3) call.ticket.reserved = 1;
        if (variant == 4) call.args_bytes = CALL_ARGS_MAX + 1u;
        if (variant == 5) call.address.system = 0;
        if (variant == 6) call.address.slot = CALL_SLOT_MAX + 1;
        remove.call = call;
        add.call = call;
        update.call = call;
        run(PEOPLE_REMOVE, &remove, sizeof remove, NULL);
        CHECK_EQ_U64(test, sink.reserves, 0);
        run(PEOPLE_ADD, &add, sizeof add, NULL);
        CHECK_EQ_U64(test, sink.reserves, 0);
        run(PEOPLE_UPDATE, &update, sizeof update, NULL);
        CHECK_EQ_U64(test, sink.reserves, 0);
    }
}

static void t_a_call_at_the_edge_of_its_ranges_is_answered(ctest_t *test) {
    people_remove remove = {.call = good_call(), .person = 1};
    remove.call.ticket.tool = CALL_TOOL_MAX;
    remove.call.ticket.caller = CALL_CALLER_LOGGED;
    remove.call.args_bytes = CALL_ARGS_MAX;
    remove.call.address.system = CALL_SYSTEM_MAX;
    remove.call.address.slot = CALL_SLOT_MAX;
    run(PEOPLE_REMOVE, &remove, sizeof remove, NULL);
    CHECK_EQ_U64(test, sink.commits, 2);
    CHECK_EQ_U64(test, answered_reason(1), PEOPLE_REJECT_NO_PERSON);
}

static void t_a_caller_ask_whose_tail_is_not_its_parts_answers_nothing(ctest_t *test) {
    caller_ask ask = {.conn = 5, .email_bytes = 7, .name_bytes = 3};
    run(PEOPLE_CALLER_ASK, &ask, sizeof ask, "a@b.orgabcd");
    CHECK_EQ_U64(test, sink.reserves, 0);
    run(PEOPLE_CALLER_ASK, &ask, sizeof ask, "a@b.orgabc");
    CHECK_EQ_U64(test, sink.commits, 2);
    ask.email_bytes = CALLER_EMAIL_MAX + 1;
    run(PEOPLE_CALLER_ASK, &ask, sizeof ask, "a@b.orgabc");
    CHECK_EQ_U64(test, sink.reserves, 0);
    ask.email_bytes = 7;
    ask.name_bytes = CALLER_NAME_MAX + 1;
    run(PEOPLE_CALLER_ASK, &ask, sizeof ask, "a@b.orgabc");
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_a_missing_state_answers_nothing(ctest_t *test) {
    people_remove remove = {.call = good_call(), .person = 1};
    direct_call call = {.kind = PEOPLE_REMOVE, .payload = &remove, .payload_bytes = sizeof remove, .seed = &seed};
    people_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    call.kind = PEOPLE_CLOCK_TICK;
    call.people = &list;
    call.seed = NULL;
    call.payload = &(clock_tick){0};
    call.payload_bytes = sizeof(clock_tick);
    people_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_the_facts_with_a_tail_unlike_their_parts_announce_nothing(ctest_t *test) {
    people_added added = {.person = 1, .name_bytes = 3, .email_bytes = 3};
    people_email_set set = {.person = 1, .email_bytes = 9};
    list.n_people = 1;
    list.person[0] = (venue_people_person){.number = 1, .active = 1};
    run(PEOPLE_ADDED, &added, sizeof added, "Ana");
    CHECK_EQ_U64(test, sink.reserves, 0);
    run(PEOPLE_EMAIL_SET, &set, sizeof set, "a@b");
    CHECK_EQ_U64(test, sink.reserves, 0);
    added.name_bytes = 65;
    run(PEOPLE_ADDED, &added, sizeof added, NULL);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

CTEST_SUITE("people_direct",
            {"an_add_whose_tail_is_not_its_parts_is_a_bad_command", t_an_add_whose_tail_is_not_its_parts_is_a_bad_command},
            {"an_add_with_a_part_past_64_bytes_is_a_bad_command", t_an_add_with_a_part_past_64_bytes_is_a_bad_command},
            {"an_update_that_gives_nothing_is_a_bad_command", t_an_update_that_gives_nothing_is_a_bad_command},
            {"an_update_whose_tail_is_not_its_parts_is_a_bad_command",
             t_an_update_whose_tail_is_not_its_parts_is_a_bad_command},
            {"a_stored_given_flag_other_than_one_counts_as_given", t_a_stored_given_flag_other_than_one_counts_as_given},
            {"a_call_out_of_range_is_dropped", t_a_call_out_of_range_is_dropped},
            {"a_call_at_the_edge_of_its_ranges_is_answered", t_a_call_at_the_edge_of_its_ranges_is_answered},
            {"a_caller_ask_whose_tail_is_not_its_parts_answers_nothing",
             t_a_caller_ask_whose_tail_is_not_its_parts_answers_nothing},
            {"a_missing_state_answers_nothing", t_a_missing_state_answers_nothing},
            {"the_facts_with_a_tail_unlike_their_parts_announce_nothing",
             t_the_facts_with_a_tail_unlike_their_parts_announce_nothing})
