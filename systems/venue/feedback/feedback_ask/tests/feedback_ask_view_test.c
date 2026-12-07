#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/feedback/feedback_ask/tests/feedback_ask_bench.h"
#include "systems/venue/feedback/feedback_view/feedback_view.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum {
    VIEW_AREA_BYTES = 1048576,
    VIEW_STEP_BYTES = 262144,
    VIEW_JOURNAL_BYTES = 4194304,
    VIEW_SENT_BYTES = 70000,
    MICROSECONDS = 1000000
};

typedef struct ask_output {
    uint16_t kind;
    uint32_t bytes;
} ask_output;

static _Alignas(8) unsigned char view_area[VIEW_AREA_BYTES];
static _Alignas(8) unsigned char view_journal[VIEW_JOURNAL_BYTES];
static _Alignas(8) unsigned char view_sent[VIEW_SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static requests_state view_book;
static venue_people_state people_shared;
static venue_people_people people;
static evtest_kit view_kit;

static const char guest_count_line[] =
    "R-1 feature idea since 2026-11-29 NEW: Show tonight's guest count | by Mira Dobreva on 2026-11-29 | no comments\n";

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
};

static const ev_instance instances[] = {
    {.module = &requests_module, .state = &view_book, .state_bytes = sizeof view_book},
    {.module = &feedback_view_module},
};

static const ev_subsystem subsystem = {.name = "feedback", .catalog = &feedback_catalog, .instances = instances,
                                       .instance_count = 2};

static const ev_kind_ref inputs[] = {
    {FEEDBACK_OPEN, &feedback_open_entry},
};

static bool view_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 1,
                            .module = "feedback.view", .area = view_area, .area_bytes = sizeof view_area,
                            .system_number = 1};
    evtest_kit_config extra = {.journal = view_journal, .journal_bytes = sizeof view_journal,
                               .step_bytes = VIEW_STEP_BYTES, .inputs = inputs, .input_count = 1};
    static const char name[] = "Mira Dobreva";
    memset(&people, 0, sizeof people);
    people.n_people = ASK_BENCH_MIRA;
    people.person[ASK_BENCH_MIRA - 1u].number = ASK_BENCH_MIRA;
    people.person[ASK_BENCH_MIRA - 1u].active = 1;
    memcpy(people.person[ASK_BENCH_MIRA - 1u].name, name, sizeof name - 1u);
    if (evtest_kit_open(&view_kit, &config, &extra, NULL) != EVTEST_OK) return false;
    return evtest_kit_preset(&view_kit, "venue.people", &people, sizeof people) == EVTEST_OK;
}

static bool asked(uint16_t tool, const char *arguments, ask_output *seen) {
    const unsigned char *payload = NULL;
    if (feedback_ask_bench_ask(tool, arguments) != EVTEST_OK || feedback_ask_bench_outputs() != 1u) return false;
    if (!feedback_ask_bench_output_payload(0, &payload, &seen->bytes) || seen->bytes > sizeof view_sent) return false;
    seen->kind = feedback_ask_bench_output_kind(0);
    memcpy(view_sent, payload, seen->bytes);
    return true;
}

static bool passed_on(const ask_output *seen) {
    evtest_event event = {.kind = seen->kind, .len = seen->bytes, .payload = view_sent,
                          .time_us = (int64_t)ASK_BENCH_NOW * MICROSECONDS};
    if (seen->kind == FEEDBACK_ANSWERED) return evtest_kit_deliver(&view_kit, &event) == EVTEST_OK;
    return evtest_kit_step(&view_kit, &event) == EVTEST_OK;
}

static bool output_found(uint16_t kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    uint32_t count = evtest_output_count(&view_kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        if (evtest_output(&view_kit.bench, index, &head, payload) && head.kind == kind) {
            *bytes = head.len;
            return true;
        }
    }
    return false;
}

static bool answered_whole(void) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    feedback_answered answered;
    if (!output_found(FEEDBACK_ANSWERED, &payload, &bytes) || bytes < sizeof answered) return false;
    memcpy(&answered, payload, sizeof answered);
    return answered.outcome == FEEDBACK_OUTCOME_CHANGED && answered.missing == 0u;
}

static bool replied(const char *text, bool is_error) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    core_buf_t buffer;
    if (!output_found(FEEDBACK_CALL_REPLY, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != feedback_ask_bench_call(0, 0).ticket.conn || fixed.is_error != (is_error ? 1u : 0u)) return false;
    if (fixed.bytes != bytes - CALL_REPLY_BYTES || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    return core_str_eq(core_buf_str(&buffer), core_str_from_cstr(text));
}

static bool shown_as(uint16_t tool, const char *arguments, const char *text, bool is_error) {
    ask_output seen = {0};
    return asked(tool, arguments, &seen) && passed_on(&seen) && replied(text, is_error);
}

static void t_a_caller_without_a_person_reads_the_old_refusal(ctest_t *test) {
    CHECK(test, ask_bench_reset() && view_open());
    ask_bench_as(0);
    CHECK(test, shown_as(FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"Show tonight's guest count\"}",
                         "Refused: you are not signed in as a person; nothing was changed.\n", true));
    CHECK(test, shown_as(FEEDBACK_TOOL_COMMENT_ON_REQUEST, "{\"id\":\"R-1\",\"text\":\"x\"}",
                         "id: there is no request R-1\n", true));
}

static void t_an_argument_error_reads_with_one_line_break(ctest_t *test) {
    CHECK(test, ask_bench_reset() && view_open());
    CHECK(test, shown_as(FEEDBACK_TOOL_REQUEST_FEATURE, "{}", "title is required\n", true));
    CHECK(test, shown_as(FEEDBACK_TOOL_LIST_REQUESTS, "{\"kind\":\"task\"}", "kind must be feature or bug\n", true));
}

static void t_a_stored_request_reads_as_added_and_listed(ctest_t *test) {
    const char *added = ask_bench_join("Added R-1.\n", guest_count_line);
    CHECK(test, ask_bench_reset() && view_open());
    CHECK(test, shown_as(FEEDBACK_TOOL_REQUEST_FEATURE, "{\"title\":\"Show tonight's guest count\"}", added, false));
    CHECK(test, answered_whole());
    ask_bench_as(ASK_BENCH_TEO);
    CHECK(test, shown_as(FEEDBACK_TOOL_LIST_REQUESTS, "{}",
                         ask_bench_join("1 request matches status=any kind=any author=anyone; showing 1-1, latest status "
                                        "change first.\n",
                                        guest_count_line),
                         false));
}

CTEST_SUITE("feedback_ask_view",
            {"a_caller_without_a_person_reads_the_old_refusal", t_a_caller_without_a_person_reads_the_old_refusal},
            {"an_argument_error_reads_with_one_line_break", t_an_argument_error_reads_with_one_line_break},
            {"a_stored_request_reads_as_added_and_listed", t_a_stored_request_reads_as_added_and_listed})
