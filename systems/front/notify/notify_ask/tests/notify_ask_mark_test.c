#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"

static char arguments[1024];
static bench_sink sink;
static char note[NOTIFY_NOTE_MAX * 2 + 1];

static bool open_two(void) {
    return notify_ask_bench_open() && ask_bench_raise_many(2);
}

static const char *noted(const char *unit, size_t times) {
    note[0] = '\0';
    for (size_t count = 0; count < times; count++) strcat(note, unit);
    strcpy(arguments, "{\"notification_id\":1,\"note\":\"");
    strcat(arguments, note);
    strcat(arguments, "\"}");
    return arguments;
}

static void t_marking_done_without_a_note_submits_one_command(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, ask_bench_marked("{\"notification_id\":1}", 1, NULL));
    CHECK(test, ask_bench_marked("{\"notification_id\":2}", 2, NULL));
}

static void t_a_long_note_goes_in_parts_and_is_shown_whole(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, ask_bench_marked(noted("\xd1\x89", 80), 1, note));
    CHECK_EQ_U64(test, strlen(note), NOTIFY_NOTE_MAX);
}

static void t_a_done_notification_is_still_sent_to_alerts(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, ask_bench_mark_done(1));
    CHECK(test, ask_bench_marked("{\"notification_id\":1}", 1, NULL));
    CHECK(test, ask_bench_marked("{\"notification_id\":1,\"note\":\"called the supplier\"}", 1, "called the supplier"));
}

static void t_a_note_is_sent_as_given_untrimmed(ctest_t *test) {
    CHECK(test, open_two());
    CHECK(test, ask_bench_marked("{\"note\":\"  two spaces each side  \",\"notification_id\":2}", 2,
                                 "  two spaces each side  "));
    CHECK(test, ask_bench_marked("{\"notification_id\":1,\"note\":\"\\u0436 \\\"quoted\\\" \\/\"}", 1,
                                 "\xd0\xb6 \"quoted\" /"));
}

static void t_the_highest_listed_id_is_found(ctest_t *test) {
    CHECK(test, notify_ask_bench_open() && ask_bench_raise_many(NOTIFY_CAP));
    CHECK(test, ask_bench_marked("{\"notification_id\":2048}", NOTIFY_CAP, NULL));
    CHECK(test, ask_bench_marked("{\"notification_id\":1}", 1, NULL));
}

static void t_a_stored_count_past_the_cap_finds_only_ids_up_to_2048(ctest_t *test) {
    CHECK(test, notify_ask_bench_open());
    ask_bench_list()->n_records = UINT32_MAX;
    CHECK(test, ask_bench_marked("{\"notification_id\":2048}", NOTIFY_CAP, NULL));
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_MARK, "{\"notification_id\":2049}",
                                  "notification_id: give a whole number from 1 to 2048."));
    ask_bench_list()->n_records = NOTIFY_CAP + 1u;
    CHECK(test, ask_bench_marked("{\"notification_id\":2048}", NOTIFY_CAP, NULL));
}

static void t_a_stored_count_below_the_id_answers_no_notification(ctest_t *test) {
    CHECK(test, open_two());
    ask_bench_list()->n_records = 0;
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_MARK, "{\"notification_id\":1}", "notification_id: no notification 1."));
    ask_bench_list()->n_records = 1;
    CHECK(test, ask_bench_marked("{\"notification_id\":1}", 1, NULL));
    CHECK(test, notify_ask_bench_refused(NOTIFY_ASK_MARK, "{\"notification_id\":2}", "notification_id: no notification 2."));
}

static void t_the_mark_carries_the_whole_call_prefix(ctest_t *test) {
    bench_scene scene = ask_bench_scene("{\"notification_id\":2}");
    call_request call = notify_ask_bench_call(NOTIFY_ASK_MARK, scene.tail_bytes);
    notify_mark_done request;
    call.ticket.caller = CALL_CALLER_LOGGED;
    call.ticket.person = UINT32_MAX;
    call.ticket.conn = UINT64_MAX;
    CHECK(test, open_two());
    ask_bench_run(&scene, &call, &sink);
    CHECK_EQ_U64(test, sink.commits, 1);
    memcpy(&request, sink.bytes[0], sizeof request);
    CHECK(test, memcmp(&request.call, &call, sizeof call) == 0);
    CHECK_EQ_U64(test, request.notification, 2);
    CHECK_EQ_U64(test, request.note_bytes, 0);
    CHECK_EQ_U64(test, request.reserved, 0);
}

CTEST_SUITE("notify_ask_mark",
            {"marking_done_without_a_note_submits_one_command", t_marking_done_without_a_note_submits_one_command},
            {"a_long_note_goes_in_parts_and_is_shown_whole", t_a_long_note_goes_in_parts_and_is_shown_whole},
            {"a_done_notification_is_still_sent_to_alerts", t_a_done_notification_is_still_sent_to_alerts},
            {"a_note_is_sent_as_given_untrimmed", t_a_note_is_sent_as_given_untrimmed},
            {"the_highest_listed_id_is_found", t_the_highest_listed_id_is_found},
            {"a_stored_count_past_the_cap_finds_only_ids_up_to_2048",
             t_a_stored_count_past_the_cap_finds_only_ids_up_to_2048},
            {"a_stored_count_below_the_id_answers_no_notification",
             t_a_stored_count_below_the_id_answers_no_notification},
            {"the_mark_carries_the_whole_call_prefix", t_the_mark_carries_the_whole_call_prefix})
