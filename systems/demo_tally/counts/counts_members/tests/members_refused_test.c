#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

enum { REFUSED_AREA_BYTES = 8192, REFUSED_JOURNAL_BYTES = 65536 };

static _Alignas(8) unsigned char refused_area[REFUSED_AREA_BYTES];
static _Alignas(8) unsigned char refused_journal[REFUSED_JOURNAL_BYTES];
static _Alignas(8) unsigned char refused_payload[CALLER_ASK_BYTES + 32];
static counts_members_state refused_members_state;
static evtest_kit refused_kit;
static bool refusing;

static void refuser_on_known(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, COUNTS_CALLER_REFUSED, CALLER_REFUSED_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = COUNTS_CALLER_KNOWN, .least = sizeof(caller_known), .entry = &caller_known_entry,
     .handle = refuser_on_known},
};

static const ev_module refuser_module = {.name = "counts.refuser", .handlers = refuser_handlers, .handler_count = 1};

static const ev_instance refused_instances[] = {
    {.module = &counts_members_module, .state = &refused_members_state, .state_bytes = sizeof refused_members_state},
    {.module = &refuser_module},
};

static const ev_subsystem refused_subsystem = {
    .name = "counts", .catalog = &counts_catalog, .instances = refused_instances, .instance_count = 2};

static const ev_kind_ref refused_inputs[] = {{COUNTS_CALLER_ASK, &caller_ask_entry}};

static bool refused_open(void) {
    evtest_config config = {.system_name = "demo_tally", .subsystem = &refused_subsystem, .module = "counts.members",
                            .area = refused_area, .area_bytes = sizeof refused_area, .system_number = 2};
    evtest_kit_config extra = {.journal = refused_journal, .journal_bytes = sizeof refused_journal,
                               .inputs = refused_inputs, .input_count = 1};
    refusing = false;
    return evtest_kit_open(&refused_kit, &config, &extra, NULL) == EVTEST_OK;
}

static evtest_rc step_ask(const char *email) {
    uint32_t length = (uint32_t)strlen(email);
    caller_ask ask = {.conn = members_bench_conn(), .email_bytes = (uint16_t)length};
    evtest_event event = {.kind = COUNTS_CALLER_ASK, .len = CALLER_ASK_BYTES + length, .payload = refused_payload,
                          .time_us = 1000, .stored = true};
    memcpy(refused_payload, &ask, sizeof ask);
    memcpy(refused_payload + sizeof ask, email, length);
    return evtest_kit_step(&refused_kit, &event);
}

static const counts_members_book *refused_book(void) {
    return evtest_state(&refused_kit.bench, "counts.members", NULL);
}

static void t_a_refused_step_adds_no_member(ctest_t *test) {
    static counts_members_book empty;
    memset(&empty, 0, sizeof empty);
    CHECK(test, refused_open());
    refusing = true;
    CHECK_EQ_I64(test, step_ask("first@example.test"), EVTEST_REFUSED);
    CHECK_EQ_MEM(test, refused_book(), sizeof empty, &empty, sizeof empty);
    refusing = false;
    CHECK_EQ_I64(test, step_ask("first@example.test"), EVTEST_OK);
    CHECK_EQ_U64(test, refused_book()->count, 1);
    CHECK_EQ_U64(test, refused_book()->members[0].person, 1);
}

static void t_a_refused_step_gives_the_next_ask_the_same_person(ctest_t *test) {
    CHECK(test, refused_open());
    CHECK_EQ_I64(test, step_ask("first@example.test"), EVTEST_OK);
    refusing = true;
    CHECK_EQ_I64(test, step_ask("second@example.test"), EVTEST_REFUSED);
    CHECK_EQ_U64(test, refused_book()->count, 1);
    refusing = false;
    CHECK_EQ_I64(test, step_ask("second@example.test"), EVTEST_OK);
    CHECK_EQ_U64(test, refused_book()->count, 2);
    CHECK_EQ_U64(test, refused_book()->members[1].person, 2);
}

CTEST_SUITE("members_refused",
            {"a_refused_step_adds_no_member", t_a_refused_step_adds_no_member},
            {"a_refused_step_gives_the_next_ask_the_same_person", t_a_refused_step_gives_the_next_ask_the_same_person})
