#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/people/people/tests/people_bench.h"

static const ev_handler *handler_of(uint16_t kind) {
    for (uint32_t index = 0; index < people_module.handler_count; index++) {
        if (people_module.handlers[index].kind == kind) return &people_module.handlers[index];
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
    static const uint16_t handled[] = {PEOPLE_ADD, PEOPLE_UPDATE, PEOPLE_REMOVE, PEOPLE_CALLER_ASK, EV_KIND_STARTED,
                                       PEOPLE_CLOCK_TICK, PEOPLE_ADDED, PEOPLE_EMAIL_SET, PEOPLE_REMOVED};
    CHECK_EQ_STR(test, people_module.name, "people.people");
    CHECK_EQ_U64(test, people_module.handler_count, sizeof handled / sizeof handled[0]);
    for (uint32_t index = 0; index < sizeof handled / sizeof handled[0]; index++) CHECK(test, handler_of(handled[index]) != NULL);
    CHECK_EQ_U64(test, people_module.read_count, 2);
    CHECK_EQ_STR(test, people_module.reads[0].selector, "people.seed");
    CHECK_EQ_STR(test, people_module.reads[1].selector, "venue.people");
    CHECK_EQ_U64(test, people_module.reads[1].bytes, VENUE_PEOPLE_STATE_BYTES);
    CHECK_EQ_U64(test, people_module.state_bytes, sizeof(people_state));
}

static void t_the_state_is_the_seed_alone(ctest_t *test) {
    CHECK_EQ_U64(test, people_module.selector_count, 1);
    CHECK_EQ_STR(test, people_module.selectors[0].name, "people.seed");
    CHECK_EQ_U64(test, people_module.selectors[0].bytes, PEOPLE_SEED_BYTES);
    CHECK_EQ_U64(test, people_module.selectors[0].fold_count, 4);
    CHECK_EQ_U64(test, people_module.selectors[0].folds[0].kind, EV_KIND_STARTED);
    CHECK_EQ_U64(test, people_module.selectors[0].folds[1].kind, PEOPLE_SEED_NEXT);
    CHECK_EQ_U64(test, people_module.selectors[0].folds[2].kind, PEOPLE_CLOCK_TICK);
    CHECK_EQ_U64(test, people_module.selectors[0].folds[3].kind, PEOPLE_CLOCK_WAKE);
}

static void t_a_resend_batch_fits_the_declared_emits(ctest_t *test) {
    const ev_emit *start_known = emit_of(handler_of(EV_KIND_STARTED), PEOPLE_CALLER_KNOWN);
    const ev_emit *tick_known = emit_of(handler_of(PEOPLE_CLOCK_TICK), PEOPLE_CALLER_KNOWN);
    CHECK(test, start_known != NULL && tick_known != NULL);
    CHECK_EQ_U64(test, start_known->most, PEOPLE_BATCH);
    CHECK_EQ_U64(test, tick_known->most, PEOPLE_BATCH);
    CHECK(test, emit_of(handler_of(PEOPLE_CLOCK_TICK), PEOPLE_SEED_NEXT) != NULL);
}

static void t_a_request_emits_at_most_one_of_each_kind(ctest_t *test) {
    static const uint16_t requests[] = {PEOPLE_ADD, PEOPLE_UPDATE, PEOPLE_REMOVE};
    for (uint32_t index = 0; index < sizeof requests / sizeof requests[0]; index++) {
        const ev_handler *handler = handler_of(requests[index]);
        CHECK(test, handler != NULL);
        for (uint32_t row = 0; handler != NULL && row < handler->emit_count; row++) CHECK_EQ_U64(test, handler->emits[row].most, 1);
        CHECK(test, emit_of(handler, PEOPLE_ANSWERED) != NULL);
        CHECK(test, emit_of(handler, PEOPLE_REJECTED) != NULL);
    }
}

static void t_the_announcing_handlers_emit_only_directory_records(ctest_t *test) {
    CHECK(test, emit_of(handler_of(PEOPLE_ADDED), PEOPLE_CALLER_KNOWN) != NULL);
    CHECK(test, emit_of(handler_of(PEOPLE_EMAIL_SET), PEOPLE_CALLER_GONE) != NULL);
    CHECK(test, emit_of(handler_of(PEOPLE_REMOVED), PEOPLE_CALLER_GONE) != NULL);
    CHECK_EQ_U64(test, handler_of(PEOPLE_REMOVED)->emit_count, 1);
}

CTEST_SUITE("people_module",
            {"the_descriptor_names_what_it_handles_and_reads", t_the_descriptor_names_what_it_handles_and_reads},
            {"the_state_is_the_seed_alone", t_the_state_is_the_seed_alone},
            {"a_resend_batch_fits_the_declared_emits", t_a_resend_batch_fits_the_declared_emits},
            {"a_request_emits_at_most_one_of_each_kind", t_a_request_emits_at_most_one_of_each_kind},
            {"the_announcing_handlers_emit_only_directory_records", t_the_announcing_handlers_emit_only_directory_records})
