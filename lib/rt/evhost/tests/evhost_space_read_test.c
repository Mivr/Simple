#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evhost/tests/kit.h"

enum {
    DEMO_GROUP_BYTES = 131072,
    DEMO_BLOCK_BYTES = 4096,
    DEMO_RESERVE_BYTES = 65536,
    DEMO_STEP_MARK = 338184,
    DEMO_PUSH_MARK = 403720,
    HEADER_BYTES = 16,
    COMMIT_BYTES = 40,
    CUT_HEAD_BYTES = 48,
    SEEN_CAP = 16,
    GARBAGE = 0x5A,
    LOW_FREE = 8,
    FILE_CAP = 65536
};

typedef struct probe_seen {
    bool answered;
    bool again;
    evhost_space space;
} probe_seen;

static evhost_config config;
static evhost_report report;
static const ports_kfs_ops_t *base_ops;
static ports_kfs_ops_t probe_ops;
static uint32_t free_calls;
static bool free_fails;
static probe_seen seen[SEEN_CAP];
static uint32_t seen_count;
static bool refuse_again;
static bool refuse_fresh;
static evhost host_copy;
static unsigned char file_before[FILE_CAP];
static unsigned char file_after[FILE_CAP];

static ports_kfs_err_t probe_free(void *context, uint64_t *free_bytes) {
    free_calls++;
    if (free_fails) return PORTS_KFS_E_IO;
    return base_ops->free_bytes(context, free_bytes);
}

static bool probe_deliver(void *context, const evhost_delivery *delivery) {
    probe_seen *entry = &seen[seen_count % SEEN_CAP];
    (void)context;
    entry->again = delivery->again;
    entry->answered = evhost_space_read(&kit_host, &entry->space);
    seen_count++;
    return !(delivery->again ? refuse_again : refuse_fresh);
}

static void probe_clear(void) {
    free_calls = 0;
    free_fails = false;
    seen_count = 0;
    refuse_again = false;
    refuse_fresh = false;
    memset(seen, 0, sizeof seen);
}

static void probe_reset(void) {
    kit_reset();
    probe_clear();
}

static void probe_setup(const ev_application *application) {
    config = kit_config(application);
    base_ops = config.files.ops;
    probe_ops = *base_ops;
    probe_ops.free_bytes = probe_free;
    config.files.ops = &probe_ops;
    config.outlet.deliver = probe_deliver;
}

static void open_probe(ctest_t *test) {
    probe_reset();
    probe_setup(&pair_application);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
}

static void open_plain(ctest_t *test) {
    kit_reset();
    CHECK_EQ_I64(test, kit_open_app(&pair_application), EVHOST_OK);
}

static void prepare_redelivery(ctest_t *test) {
    open_plain(test);
    CHECK_EQ_I64(test, kit_ask(21, ACT_EFFECT), EVHOST_OK);
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    evhost_close(&kit_host);
    probe_clear();
}

static void expect_refused(ctest_t *test, const evhost *host) {
    evhost_space space;
    memset(&space, GARBAGE, sizeof space);
    CHECK(test, !evhost_space_read(host, &space));
    CHECK_EQ_U64(test, space.free_bytes, 0);
    CHECK_EQ_U64(test, space.step_mark, 0);
    CHECK_EQ_U64(test, space.push_mark, 0);
}

static void t_space_read_is_false_before_open(ctest_t *test) {
    kit_reset();
    expect_refused(test, &kit_host);
}

static void t_space_read_is_false_after_a_failed_open(ctest_t *test) {
    uint64_t reserve;
    prepare_redelivery(test);
    probe_setup(&pair_application);
    reserve = config.reserve_bytes;
    config.reserve_bytes = 0;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_ARG);
    expect_refused(test, &kit_host);
    config.reserve_bytes = reserve;
    free_fails = true;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_IO);
    expect_refused(test, &kit_host);
    free_fails = false;
    refuse_again = true;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OUTLET);
    expect_refused(test, &kit_host);
}

static void t_space_read_is_false_after_close(ctest_t *test) {
    evhost_space space;
    open_probe(test);
    CHECK(test, evhost_space_read(&kit_host, &space));
    evhost_close(&kit_host);
    expect_refused(test, &kit_host);
    evhost_close(&kit_host);
    expect_refused(test, &kit_host);
}

static void t_space_read_is_false_after_a_run_that_closes_the_host(ctest_t *test) {
    open_probe(test);
    free_fails = true;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IO);
    CHECK(test, !evhost_is_open(&kit_host));
    expect_refused(test, &kit_host);
    free_fails = false;
    CHECK_EQ_I64(test, kit_open(&config, NULL), EVHOST_OK);
    refuse_fresh = true;
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OUTLET);
    expect_refused(test, &kit_host);
}

static void t_space_read_answers_during_redelivery(ctest_t *test) {
    uint64_t expected = 0;
    evhost_space after;
    prepare_redelivery(test);
    probe_setup(&pair_application);
    CHECK_EQ_I64(test, base_ops->free_bytes(config.files.ctx, &expected), PORTS_KFS_OK);
    CHECK_EQ_I64(test, kit_open(&config, &report), EVHOST_OK);
    CHECK_EQ_U64(test, report.redelivered, 1);
    CHECK(test, seen_count > 0);
    CHECK(test, seen[0].again && seen[0].answered);
    CHECK_EQ_U64(test, seen[0].space.free_bytes, expected);
    CHECK_EQ_U64(test, seen[0].space.free_bytes, report.free_bytes);
    CHECK(test, evhost_space_read(&kit_host, &after));
    CHECK_EQ_U64(test, after.free_bytes, expected);
}

static void t_space_read_answers_inside_deliver(ctest_t *test) {
    uint64_t claimed;
    open_probe(test);
    claimed = kit_host.step_mark + 100;
    seen_count = 0;
    CHECK_EQ_I64(test, kit_ask(1, ACT_REPLY), EVHOST_OK);
    kit_tearing.free_claimed = claimed;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_OK);
    kit_tearing.free_claimed = 0;
    CHECK(test, seen_count > 0);
    CHECK(test, seen[0].answered && !seen[0].again);
    CHECK_EQ_U64(test, seen[0].space.free_bytes, claimed);
    CHECK_EQ_U64(test, seen[0].space.step_mark, kit_host.step_mark);
    CHECK_EQ_U64(test, seen[0].space.push_mark, kit_host.push_mark);
    CHECK_EQ_U64(test, free_calls, 2);
}

static uint64_t slack_of(const evhost_config *built) {
    return 2u * (uint64_t)built->block_bytes;
}

static uint64_t floor_of(const evhost_config *built) {
    const ev_application *application = built->application;
    uint64_t slack = slack_of(built);
    uint64_t cut = CUT_HEAD_BYTES + built->group_bytes + COMMIT_BYTES + slack;
    uint64_t total = cut + HEADER_BYTES + RAWFILE_MAX_BODY_BYTES + COMMIT_BYTES + slack;
    for (uint16_t system = 0; system < application->system_count; system++) {
        total += application->systems[system]->step_bytes + COMMIT_BYTES + slack;
    }
    return total;
}

static uint64_t step_of(const evhost_config *built) {
    return floor_of(built) + built->group_bytes + COMMIT_BYTES + slack_of(built);
}

static void expect_formula(ctest_t *test, const evhost_config *built) {
    evhost_space space;
    CHECK_EQ_I64(test, kit_open(built, NULL), EVHOST_OK);
    CHECK(test, evhost_space_read(&kit_host, &space));
    CHECK_EQ_U64(test, space.step_mark, step_of(built));
    CHECK_EQ_U64(test, space.push_mark, step_of(built) + built->reserve_bytes);
    CHECK_EQ_U64(test, space.free_bytes, kit_host.free_bytes);
    evhost_close(&kit_host);
}

static void t_space_read_marks_equal_the_section_8_7_figures(ctest_t *test) {
    kit_reset();
    config = kit_config(&pair_demo_application);
    config.group_bytes = DEMO_GROUP_BYTES;
    config.block_bytes = DEMO_BLOCK_BYTES;
    config.reserve_bytes = DEMO_RESERVE_BYTES;
    expect_formula(test, &config);
    CHECK_EQ_U64(test, step_of(&config), DEMO_STEP_MARK);
    CHECK_EQ_U64(test, step_of(&config) + config.reserve_bytes, DEMO_PUSH_MARK);
    kit_reset();
    config = kit_config(&pair_application);
    expect_formula(test, &config);
}

static void settle_at(ctest_t *test, uint64_t free_bytes, evhost_space *space) {
    kit_tearing.free_claimed = free_bytes;
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK(test, evhost_space_read(&kit_host, space));
    CHECK_EQ_U64(test, space->free_bytes, free_bytes);
}

static void expect_push_at(ctest_t *test, uint64_t free_bytes, evhost_rc expected) {
    evhost_space space;
    settle_at(test, free_bytes, &space);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), expected);
    CHECK_EQ_I64(test, expected == EVHOST_FULL, space.free_bytes < space.push_mark);
}

static void t_push_is_full_exactly_below_the_push_mark(ctest_t *test) {
    evhost_space space;
    open_plain(test);
    CHECK(test, evhost_space_read(&kit_host, &space));
    expect_push_at(test, space.push_mark - 1, EVHOST_FULL);
    expect_push_at(test, space.push_mark, EVHOST_OK);
    expect_push_at(test, space.push_mark + 1, EVHOST_OK);
    expect_push_at(test, space.push_mark - 1, EVHOST_FULL);
}

static void expect_run_at(ctest_t *test, uint64_t free_bytes, evhost_rc expected) {
    evhost_space space;
    kit_tearing.free_claimed = 0;
    CHECK_EQ_I64(test, kit_drain(NULL), EVHOST_IDLE);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
    kit_tearing.free_claimed = free_bytes;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), expected);
    CHECK(test, evhost_space_read(&kit_host, &space));
    CHECK_EQ_U64(test, space.free_bytes, free_bytes);
    CHECK_EQ_I64(test, expected == EVHOST_LOW_SPACE, space.free_bytes < space.step_mark);
    CHECK(test, evhost_is_open(&kit_host));
}

static void t_run_is_low_space_exactly_below_the_step_mark(ctest_t *test) {
    evhost_space space;
    open_plain(test);
    CHECK(test, evhost_space_read(&kit_host, &space));
    expect_run_at(test, space.step_mark - 1, EVHOST_LOW_SPACE);
    expect_run_at(test, space.step_mark, EVHOST_OK);
    expect_run_at(test, space.step_mark + 1, EVHOST_OK);
    expect_run_at(test, space.step_mark - 1, EVHOST_LOW_SPACE);
}

static void t_an_idle_run_still_refreshes_the_reading(ctest_t *test) {
    evhost_space space;
    open_plain(test);
    kit_tearing.free_claimed = kit_host.push_mark - 1;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK(test, evhost_space_read(&kit_host, &space));
    CHECK(test, space.free_bytes < space.push_mark);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_FULL);
    kit_tearing.free_claimed = LOW_FREE;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK(test, evhost_space_read(&kit_host, &space));
    CHECK_EQ_U64(test, space.free_bytes, LOW_FREE);
    kit_tearing.free_claimed = 0;
    CHECK_EQ_I64(test, evhost_run(&kit_host, NULL), EVHOST_IDLE);
    CHECK(test, evhost_space_read(&kit_host, &space));
    CHECK(test, space.free_bytes >= space.push_mark);
    CHECK_EQ_I64(test, kit_ask(1, ACT_QUIET), EVHOST_OK);
}

static void snapshot(ctest_t *test, unsigned char *into, uint64_t *size) {
    memset(into, 0, FILE_CAP);
    *size = 0;
    CHECK(test, kit_read_file(into, FILE_CAP, size));
}

static void t_space_read_writes_nothing(ctest_t *test) {
    uint64_t before_size = 0;
    uint64_t after_size = 0;
    uint64_t steps;
    evhost_space space;
    open_probe(test);
    CHECK_EQ_I64(test, kit_ask(3, ACT_QUIET), EVHOST_OK);
    snapshot(test, file_before, &before_size);
    memcpy(&host_copy, &kit_host, sizeof host_copy);
    steps = simfs_steps(&kit_fs);
    free_calls = 0;
    for (uint32_t round = 0; round < 3; round++) CHECK(test, evhost_space_read(&kit_host, &space));
    snapshot(test, file_after, &after_size);
    CHECK_EQ_U64(test, free_calls, 0);
    CHECK_EQ_U64(test, simfs_steps(&kit_fs), steps);
    CHECK_EQ_U64(test, after_size, before_size);
    CHECK_EQ_MEM(test, file_after, FILE_CAP, file_before, FILE_CAP);
    CHECK_EQ_MEM(test, &kit_host, sizeof kit_host, &host_copy, sizeof host_copy);
    CHECK_EQ_U64(test, evinbox_count(&kit_host.inboxes[FRONT]), 1);
}

static void t_space_read_refuses_null_arguments(ctest_t *test) {
    evhost_space space;
    open_plain(test);
    memset(&space, GARBAGE, sizeof space);
    CHECK(test, !evhost_space_read(NULL, &space));
    CHECK_EQ_U64(test, space.free_bytes, 0);
    CHECK_EQ_U64(test, space.step_mark, 0);
    CHECK_EQ_U64(test, space.push_mark, 0);
    CHECK(test, !evhost_space_read(&kit_host, NULL));
    CHECK(test, !evhost_space_read(NULL, NULL));
    CHECK(test, evhost_is_open(&kit_host));
    CHECK(test, evhost_space_read(&kit_host, &space));
}

CTEST_SUITE("evhost_space_read",
            {"space_read_is_false_before_open", t_space_read_is_false_before_open},
            {"space_read_is_false_after_a_failed_open", t_space_read_is_false_after_a_failed_open},
            {"space_read_is_false_after_close", t_space_read_is_false_after_close},
            {"space_read_is_false_after_a_run_that_closes_the_host",
             t_space_read_is_false_after_a_run_that_closes_the_host},
            {"space_read_answers_during_redelivery", t_space_read_answers_during_redelivery},
            {"space_read_answers_inside_deliver", t_space_read_answers_inside_deliver},
            {"space_read_marks_equal_the_section_8_7_figures", t_space_read_marks_equal_the_section_8_7_figures},
            {"push_is_full_exactly_below_the_push_mark", t_push_is_full_exactly_below_the_push_mark},
            {"run_is_low_space_exactly_below_the_step_mark", t_run_is_low_space_exactly_below_the_step_mark},
            {"an_idle_run_still_refreshes_the_reading", t_an_idle_run_still_refreshes_the_reading},
            {"space_read_writes_nothing", t_space_read_writes_nothing},
            {"space_read_refuses_null_arguments", t_space_read_refuses_null_arguments})
