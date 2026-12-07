#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/tests/requests_bench.h"
#include "systems/venue/feedback/requests/tests/requests_direct.h"

static const int64_t NOW_US = INT64_C(1795600000000000);

static requests_book book;
static direct_sink sink;
static unsigned char packed[1100];
static const unsigned char noise[64] = {0};

static void seed_one(void) {
    feedback_opened opened = {.request = 1, .author = BENCH_MIRA, .title_bytes = 5, .body_bytes = 4, .kind = 1};
    direct_call call = {.kind = FEEDBACK_OPENED, .payload = packed, .payload_bytes = sizeof opened + 9, .time_us = NOW_US};
    memset(&book, 0, sizeof book);
    memcpy(packed, &opened, sizeof opened);
    memcpy(packed + sizeof opened, "LampsDim.", 9);
    requests_direct_fold(&book, &call);
}

static bool refused_malformed(uint8_t command) {
    return sink.commits == 2 && sink.kinds[0] == FEEDBACK_REJECTED && sink.kinds[1] == FEEDBACK_ANSWERED &&
           sink.bytes[0][offsetof(feedback_rejected, reason)] == FEEDBACK_REJECT_MALFORMED &&
           sink.bytes[0][offsetof(feedback_rejected, command)] == command;
}

static void t_open_malformed_reserved_bytes_and_tails(ctest_t *test) {
    feedback_open request = {.call = requests_bench_call(BENCH_TEO, 0), .title_bytes = 4, .kind = FEEDBACK_KIND_BUG};
    direct_call call = {.kind = FEEDBACK_OPEN, .payload = &request, .payload_bytes = sizeof request, .tail = (const unsigned char *)"Door",
                        .tail_bytes = 4, .book = &book, .time_us = NOW_US};
    seed_one();
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], FEEDBACK_OPENED);
    request.reserved[2] = 1;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_OPEN));
    request.reserved[2] = 0;
    call.tail_bytes = 3;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_OPEN));
    call.tail_bytes = 5;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_OPEN));
}

static void t_edit_malformed_reserved_bytes_and_tails(ctest_t *test) {
    feedback_edit request = {.call = requests_bench_call(BENCH_MIRA, 0), .request = 1, .body_bytes = 3, .edits = FEEDBACK_EDITS_BODY};
    direct_call call = {.kind = FEEDBACK_EDIT, .payload = &request, .payload_bytes = sizeof request, .tail = (const unsigned char *)"abc",
                        .tail_bytes = 3, .book = &book, .time_us = NOW_US};
    seed_one();
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], FEEDBACK_EDITED);
    request.reserved[0] = 1;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_EDIT));
    request.reserved[0] = 0;
    call.tail_bytes = 2;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_EDIT));
}

static void t_comment_malformed_reserved_bytes_and_tails(ctest_t *test) {
    feedback_comment request = {.call = requests_bench_call(BENCH_TEO, 0), .request = 1, .text_bytes = 4};
    direct_call call = {.kind = FEEDBACK_COMMENT, .payload = &request, .payload_bytes = sizeof request, .tail = (const unsigned char *)"abcd",
                        .tail_bytes = 4, .book = &book, .time_us = NOW_US};
    seed_one();
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], FEEDBACK_COMMENTED);
    request.reserved = 1;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_COMMENT));
    request.reserved = 0;
    call.tail_bytes = 5;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_COMMENT));
}

static void t_set_status_malformed_reserved_bytes_notes_and_tails(ctest_t *test) {
    feedback_set_status request = {.call = requests_bench_call(BENCH_TEO, 0), .request = 1, .note_bytes = 2, .status = FEEDBACK_STATUS_DONE};
    direct_call call = {.kind = FEEDBACK_SET_STATUS, .payload = &request, .payload_bytes = sizeof request, .tail = (const unsigned char *)"ok",
                        .tail_bytes = 2, .book = &book, .time_us = NOW_US};
    seed_one();
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], FEEDBACK_STATUS_SET);
    request.reserved[4] = 1;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_SET_STATUS));
    request.reserved[4] = 0;
    call.tail_bytes = 1;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_SET_STATUS));
    request.note_bytes = FEEDBACK_NOTE_MAX + 1;
    call.tail = noise;
    call.tail_bytes = FEEDBACK_NOTE_MAX + 1;
    requests_direct_run(&call, &sink);
    CHECK(test, refused_malformed(FEEDBACK_COMMAND_SET_STATUS));
}

static void t_comment_bad_length_above_the_maximum(ctest_t *test) {
    feedback_comment request = {.call = requests_bench_call(BENCH_TEO, 0), .request = 1, .text_bytes = FEEDBACK_COMMENT_MAX + 1};
    direct_call call = {.kind = FEEDBACK_COMMENT, .payload = &request, .payload_bytes = sizeof request, .tail = packed,
                        .tail_bytes = FEEDBACK_COMMENT_MAX + 1, .book = &book, .time_us = NOW_US};
    seed_one();
    memset(packed, 'c', sizeof packed);
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], FEEDBACK_REJECTED);
    CHECK_EQ_U64(test, sink.bytes[0][offsetof(feedback_rejected, reason)], FEEDBACK_REJECT_BAD_LENGTH);
    request.text_bytes = FEEDBACK_COMMENT_MAX;
    call.tail_bytes = FEEDBACK_COMMENT_MAX;
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.kinds[0], FEEDBACK_COMMENTED);
}

static void t_a_call_outside_its_ranges_is_dropped_without_an_answer(ctest_t *test) {
    feedback_comment request = {.call = requests_bench_call(BENCH_TEO, 0), .request = 1, .text_bytes = 4};
    direct_call call = {.kind = FEEDBACK_COMMENT, .payload = &request, .payload_bytes = sizeof request, .tail = (const unsigned char *)"abcd",
                        .tail_bytes = 4, .book = &book, .time_us = NOW_US};
    seed_one();
    request.call.ticket.reserved = 1;
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    request.call.ticket.reserved = 0;
    request.call.ticket.caller = 4;
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    request.call.ticket.caller = CALL_CALLER_PERSON;
    request.call.address.slot = 0;
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    request.call.address.slot = BENCH_SLOT;
    request.call.args_bytes = CALL_ARGS_MAX + 1u;
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_null_arguments_yield_nothing(ctest_t *test) {
    feedback_open request = {.call = requests_bench_call(BENCH_TEO, 0), .title_bytes = 4, .kind = FEEDBACK_KIND_BUG};
    direct_call call = {.kind = FEEDBACK_OPEN, .payload = &request, .payload_bytes = sizeof request, .tail = (const unsigned char *)"Door",
                        .tail_bytes = 4, .book = NULL, .time_us = NOW_US};
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
    call.kind = FEEDBACK_OPENED;
    requests_direct_run(&call, &sink);
    CHECK_EQ_U64(test, sink.reserves, 0);
}

static void t_a_fold_of_a_tail_unlike_its_lengths_is_counted_not_applied(ctest_t *test) {
    feedback_opened opened = {.request = 2, .author = BENCH_TEO, .title_bytes = 5, .body_bytes = 4, .kind = 1};
    direct_call call = {.kind = FEEDBACK_OPENED, .payload = packed, .payload_bytes = sizeof opened + 8, .time_us = NOW_US};
    seed_one();
    memcpy(packed, &opened, sizeof opened);
    memcpy(packed + sizeof opened, "LampsDim.", 9);
    requests_direct_fold(&book, &call);
    CHECK_EQ_U64(test, book.n_requests, 1);
    CHECK_EQ_U64(test, book.n_unapplied, 1);
    opened.title_bytes = FEEDBACK_TITLE_MAX + 1;
    memcpy(packed, &opened, sizeof opened);
    call.payload_bytes = sizeof opened + FEEDBACK_TITLE_MAX + 1 + 4;
    requests_direct_fold(&book, &call);
    CHECK_EQ_U64(test, book.n_requests, 1);
    CHECK_EQ_U64(test, book.n_unapplied, 2);
}

CTEST_SUITE("requests_direct",
            {"open_malformed_reserved_bytes_and_tails", t_open_malformed_reserved_bytes_and_tails},
            {"edit_malformed_reserved_bytes_and_tails", t_edit_malformed_reserved_bytes_and_tails},
            {"comment_malformed_reserved_bytes_and_tails", t_comment_malformed_reserved_bytes_and_tails},
            {"set_status_malformed_reserved_bytes_notes_and_tails", t_set_status_malformed_reserved_bytes_notes_and_tails},
            {"comment_bad_length_above_the_maximum", t_comment_bad_length_above_the_maximum},
            {"a_call_outside_its_ranges_is_dropped_without_an_answer", t_a_call_outside_its_ranges_is_dropped_without_an_answer},
            {"null_arguments_yield_nothing", t_null_arguments_yield_nothing},
            {"a_fold_of_a_tail_unlike_its_lengths_is_counted_not_applied", t_a_fold_of_a_tail_unlike_its_lengths_is_counted_not_applied})
