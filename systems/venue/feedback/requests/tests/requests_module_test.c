#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/requests/requests.h"

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < requests_module.handler_count; index++) {
        if (requests_module.handlers[index].kind == kind) return &requests_module.handlers[index];
    }
    return NULL;
}

static const ev_emit *emit_of(const ev_handler *handler, uint16_t kind) {
    for (uint32_t index = 0; handler != NULL && index < handler->emit_count; index++) {
        if (handler->emits[index].kind == kind) return &handler->emits[index];
    }
    return NULL;
}

static void t_the_descriptor_names_what_it_handles_and_reads(ctest_t *test) {
    static const uint16_t handled[] = {FEEDBACK_OPEN, FEEDBACK_EDIT, FEEDBACK_SET_STATUS, FEEDBACK_COMMENT};
    CHECK_EQ_STR(test, requests_module.name, "feedback.requests");
    CHECK_EQ_U64(test, requests_module.handler_count, sizeof handled / sizeof handled[0]);
    for (uint32_t index = 0; index < sizeof handled / sizeof handled[0]; index++) CHECK(test, handler_of(handled[index]) != NULL);
    CHECK_EQ_U64(test, requests_module.read_count, 1);
    CHECK_EQ_STR(test, requests_module.reads[0].selector, "feedback.book");
    CHECK_EQ_U64(test, requests_module.reads[0].bytes, REQUESTS_BOOK_BYTES);
    CHECK_EQ_U64(test, requests_module.state_bytes, sizeof(requests_state));
}

static void t_the_state_is_the_book_alone(ctest_t *test) {
    static const uint16_t folded[] = {FEEDBACK_OPENED, FEEDBACK_EDITED, FEEDBACK_STATUS_SET, FEEDBACK_COMMENTED,
                                      FEEDBACK_REJECTED};
    CHECK_EQ_U64(test, requests_module.selector_count, 1);
    CHECK_EQ_STR(test, requests_module.selectors[0].name, "feedback.book");
    CHECK_EQ_U64(test, requests_module.selectors[0].bytes, REQUESTS_BOOK_BYTES);
    CHECK_EQ_U64(test, requests_module.selectors[0].fold_count, sizeof folded / sizeof folded[0]);
    for (uint32_t index = 0; index < sizeof folded / sizeof folded[0]; index++) {
        CHECK_EQ_U64(test, requests_module.selectors[0].folds[index].kind, folded[index]);
    }
}

static void t_a_request_emits_at_most_one_of_each_kind(ctest_t *test) {
    static const uint16_t requests[] = {FEEDBACK_OPEN, FEEDBACK_EDIT, FEEDBACK_SET_STATUS, FEEDBACK_COMMENT};
    for (uint32_t index = 0; index < sizeof requests / sizeof requests[0]; index++) {
        const ev_handler *handler = handler_of(requests[index]);
        CHECK(test, handler != NULL);
        for (uint32_t row = 0; handler != NULL && row < handler->emit_count; row++) CHECK_EQ_U64(test, handler->emits[row].most, 1);
        CHECK(test, emit_of(handler, FEEDBACK_ANSWERED) != NULL);
        CHECK(test, emit_of(handler, FEEDBACK_REJECTED) != NULL);
    }
}

static void t_each_request_emits_its_own_fact(ctest_t *test) {
    CHECK(test, emit_of(handler_of(FEEDBACK_OPEN), FEEDBACK_OPENED) != NULL);
    CHECK(test, emit_of(handler_of(FEEDBACK_EDIT), FEEDBACK_EDITED) != NULL);
    CHECK(test, emit_of(handler_of(FEEDBACK_SET_STATUS), FEEDBACK_STATUS_SET) != NULL);
    CHECK(test, emit_of(handler_of(FEEDBACK_COMMENT), FEEDBACK_COMMENTED) != NULL);
    CHECK_EQ_U64(test, handler_of(FEEDBACK_OPEN)->emit_count, 3);
}

static void t_the_limits_are_the_old_ones_and_the_book_is_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, FEEDBACK_CAP, 1024);
    CHECK_EQ_U64(test, FEEDBACK_COMMENTS_CAP, 4096);
    CHECK_EQ_U64(test, FEEDBACK_CHANGES_CAP, 4096);
    CHECK_EQ_U64(test, FEEDBACK_TITLE_MAX, 160);
    CHECK_EQ_U64(test, FEEDBACK_BODY_MAX, 4096);
    CHECK_EQ_U64(test, FEEDBACK_COMMENT_MAX, 1024);
    CHECK_EQ_U64(test, FEEDBACK_NOTE_MAX, 48);
    CHECK_EQ_U64(test, sizeof(requests_entry), 224);
    CHECK_EQ_U64(test, sizeof(requests_book), 1146912);
    CHECK_EQ_U64(test, REQUESTS_BODY_POOL_BYTES, 262144);
}

CTEST_SUITE("requests_module",
            {"the_descriptor_names_what_it_handles_and_reads", t_the_descriptor_names_what_it_handles_and_reads},
            {"the_state_is_the_book_alone", t_the_state_is_the_book_alone},
            {"a_request_emits_at_most_one_of_each_kind", t_a_request_emits_at_most_one_of_each_kind},
            {"each_request_emits_its_own_fact", t_each_request_emits_its_own_fact},
            {"the_limits_are_the_old_ones_and_the_book_is_pinned", t_the_limits_are_the_old_ones_and_the_book_is_pinned})
