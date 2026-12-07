#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"
#include "lib/rt/evhost/tests/wide.h"

enum { FILE_COPY_BYTES = 256 * 1024, MAX_INPUTS = 32 };

static evhost_config config;
static unsigned char first_file[FILE_COPY_BYTES];
static unsigned char second_file[FILE_COPY_BYTES];

typedef struct step_input {
    uint16_t system;
    uint16_t kind;
    rawfile_type type;
} step_input;

static uint32_t inputs_after(uint64_t offset, step_input *inputs) {
    uint32_t count = kit_walk();
    uint32_t found = 0;
    for (uint32_t index = 0; index < count && found < MAX_INPUTS; index++) {
        const kit_record *record = &kit_records[index];
        bool input = record->type == RAWFILE_RECEIVED || (record->type == RAWFILE_EVENT && record->cause == 0);
        if (record->offset < offset || !input) continue;
        inputs[found++] = (step_input){.system = record->system, .kind = record->kind, .type = record->type};
    }
    return found;
}

static void open_with_steps(ctest_t *test, const ev_application *application, uint16_t steps) {
    kit_reset();
    config = kit_config(application);
    config.group_steps = steps;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
}

static void t_order_round_robin_starts_at_system_zero_after_open(ctest_t *test) {
    step_input inputs[MAX_INPUTS];
    uint64_t end;
    evhost_ran ran;
    open_with_steps(test, &pair_application, 8);
    CHECK_EQ_I64(test, kit_job(1), EVHOST_OK);
    CHECK_EQ_I64(test, kit_job(2), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(3, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(4, ACT_QUIET), EVHOST_OK);
    end = evhost_synced_end(&kit_host);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 4);
    CHECK_EQ_U64(test, inputs_after(end, inputs), 4);
    CHECK_EQ_U64(test, inputs[0].system, FRONT);
    CHECK_EQ_U64(test, inputs[1].system, BACK);
    CHECK_EQ_U64(test, inputs[2].system, FRONT);
    CHECK_EQ_U64(test, inputs[3].system, BACK);
    CHECK_EQ_U64(test, kit_host.last_system, BACK);
}

static void t_order_next_group_starts_after_the_last_system(ctest_t *test) {
    step_input inputs[MAX_INPUTS];
    uint64_t end;
    open_with_steps(test, &pair_application, 1);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, kit_job(3), EVHOST_OK);
    end = evhost_synced_end(&kit_host);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_U64(test, inputs_after(end, inputs), 3);
    CHECK_EQ_U64(test, inputs[0].system, FRONT);
    CHECK_EQ_U64(test, inputs[1].system, BACK);
    CHECK_EQ_U64(test, inputs[2].system, FRONT);
}

static void check_link_and_inbox_alternate(ctest_t *test, uint64_t end) {
    step_input inputs[MAX_INPUTS];
    CHECK_EQ_U64(test, inputs_after(end, inputs), 6);
    for (uint32_t index = 0; index < 6; index++) {
        CHECK_EQ_U64(test, inputs[index].system, BACK);
        CHECK_EQ_I64(test, inputs[index].type, index % 2 == 0 ? RAWFILE_EVENT : RAWFILE_RECEIVED);
        CHECK_EQ_U64(test, inputs[index].kind, index % 2 == 0 ? WORK_JOB : BACK_ORDER);
    }
}

static void t_order_link_and_inbox_alternate_starting_with_the_inbox(ctest_t *test) {
    uint64_t end;
    open_with_steps(test, &pair_application, 8);
    for (uint64_t value = 1; value <= 3; value++) CHECK_EQ_I64(test, kit_ask(value, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    for (uint64_t value = 1; value <= 3; value++) CHECK_EQ_I64(test, kit_job(value), EVHOST_OK);
    end = evhost_synced_end(&kit_host);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    check_link_and_inbox_alternate(test, end);
}

static void t_order_link_alone_is_taken_without_an_inbox_entry(ctest_t *test) {
    evhost_ran ran;
    open_with_steps(test, &pair_application, 8);
    CHECK_EQ_I64(test, kit_ask(9, ACT_ORDER), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 1);
    CHECK(test, kit_host.inboxes[BACK].inbox_next);
}

static void t_order_group_closes_at_group_steps(ctest_t *test) {
    evhost_ran ran;
    open_with_steps(test, &pair_application, 2);
    for (uint64_t value = 1; value <= 5; value++) CHECK_EQ_I64(test, kit_ask(value, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 2);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 3);
}

static void t_order_group_closes_after_a_refused_step(ctest_t *test) {
    evhost_ran ran;
    open_with_steps(test, &pair_application, 8);
    CHECK_EQ_I64(test, kit_ask(1, ACT_REFUSE), EVHOST_OK);
    CHECK_EQ_I64(test, kit_ask(2, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 1);
    CHECK_EQ_U64(test, ran.refused, 1);
    CHECK_EQ_U64(test, ran.records, 2);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
}

static evhost_rc push_largest_bulk(uint64_t value) {
    static _Alignas(8) unsigned char payload[sizeof(wide_bulk) + BULK_TAIL_MAX];
    wide_bulk bulk = {.value = value, .act = 0, .tail_bytes = BULK_TAIL_MAX, .reserved = 0};
    evhost_input input = kit_input(VENUE, HALL_BULK, payload, sizeof payload);
    memset(payload, 'b', sizeof payload);
    memcpy(payload, &bulk, sizeof bulk);
    return evhost_push(&kit_host, &input);
}

static void t_order_group_closes_when_a_ready_system_does_not_fit(ctest_t *test) {
    evhost_ran ran;
    open_with_steps(test, &wide_application, 8);
    CHECK_EQ_I64(test, push_largest_bulk(1), EVHOST_OK);
    CHECK_EQ_I64(test, push_largest_bulk(2), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 1);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 1);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_IDLE);
}

static void t_order_group_closes_after_a_round_without_a_step(ctest_t *test) {
    evhost_ran ran;
    open_with_steps(test, &pair_application, 8);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_OK);
    CHECK_EQ_U64(test, ran.steps, 1);
    CHECK_EQ_U64(test, ran.bytes, 64);
}

static void t_order_idle_when_nothing_is_ready_writes_nothing(ctest_t *test) {
    uint64_t steps;
    evhost_ran ran;
    open_with_steps(test, &pair_application, 8);
    steps = simfs_steps(&kit_fs);
    CHECK_EQ_I64(test, evhost_run(&kit_host, &ran), EVHOST_IDLE);
    CHECK_EQ_U64(test, ran.steps, 0);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
    CHECK(test, evhost_is_open(&kit_host));
}

static uint64_t scenario(ctest_t *test, unsigned char *copy) {
    uint64_t size = 0;
    open_with_steps(test, &pair_application, 3);
    for (uint64_t value = 1; value <= 6; value++) CHECK_EQ_I64(test, kit_ask(value, (uint16_t)(value % 3)), EVHOST_OK);
    for (uint64_t value = 1; value <= 3; value++) CHECK_EQ_I64(test, kit_job(value * 10u), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    CHECK(test, kit_read_file(copy, FILE_COPY_BYTES, &size));
    return size;
}

static void t_order_same_inputs_give_a_byte_identical_file(ctest_t *test) {
    uint64_t first = scenario(test, first_file);
    uint64_t second = scenario(test, second_file);
    CHECK(test, first > 1000);
    CHECK_EQ_MEM(test, first_file, first, second_file, second);
}

static void t_order_run_before_open_is_not_open(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_NOT_OPEN);
    CHECK_EQ_I64(test, evhost_run(NULL, NULL), EVHOST_ARG);
}

CTEST_SUITE("evhost_order",
            {"order_round_robin_starts_at_system_zero_after_open",
             t_order_round_robin_starts_at_system_zero_after_open},
            {"order_next_group_starts_after_the_last_system", t_order_next_group_starts_after_the_last_system},
            {"order_link_and_inbox_alternate_starting_with_the_inbox",
             t_order_link_and_inbox_alternate_starting_with_the_inbox},
            {"order_link_alone_is_taken_without_an_inbox_entry", t_order_link_alone_is_taken_without_an_inbox_entry},
            {"order_group_closes_at_group_steps", t_order_group_closes_at_group_steps},
            {"order_group_closes_after_a_refused_step", t_order_group_closes_after_a_refused_step},
            {"order_group_closes_when_a_ready_system_does_not_fit",
             t_order_group_closes_when_a_ready_system_does_not_fit},
            {"order_group_closes_after_a_round_without_a_step", t_order_group_closes_after_a_round_without_a_step},
            {"order_idle_when_nothing_is_ready_writes_nothing", t_order_idle_when_nothing_is_ready_writes_nothing},
            {"order_same_inputs_give_a_byte_identical_file", t_order_same_inputs_give_a_byte_identical_file},
            {"order_run_before_open_is_not_open", t_order_run_before_open_is_not_open})
