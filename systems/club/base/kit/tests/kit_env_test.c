#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/base/kit/kit.h"

typedef struct {
    void *ctx;
    uint8_t slice;
    const ev_t *command;
    ev_t *facts;
    size_t cap;
    size_t *n_facts;
    unsigned calls;
} seen_t;

static seen_t g_seen;
static const char g_slice_memory[] = "invented";

static const void *spy_slice(void *ctx, uint8_t slice) {
    g_seen.ctx = ctx;
    g_seen.slice = slice;
    g_seen.calls++;
    return g_slice_memory;
}

static club_submit_rc_t spy_submit(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts) {
    g_seen.ctx = ctx;
    g_seen.command = command;
    g_seen.facts = facts;
    g_seen.cap = cap;
    g_seen.n_facts = n_facts;
    g_seen.calls++;
    if (n_facts != NULL) *n_facts = 3;
    return CLUB_SUBMIT_TOO_MANY_FACTS;
}

static int g_ctx_marker;

static club_env_t spy_env(void) {
    club_env_t env;
    memset(&env, 0, sizeof env);
    env.slices = (club_slices_t){&g_ctx_marker, spy_slice};
    env.sink = (club_sink_t){&g_ctx_marker, spy_submit};
    return env;
}

static void t_slice_passes_ctx_and_id_and_returns_the_callback_answer(ctest_t *t) {
    club_env_t env = spy_env();
    CHECK(t, club_slice(&env, 24) == g_slice_memory);
    CHECK(t, g_seen.ctx == &g_ctx_marker);
    CHECK_EQ_U64(t, g_seen.slice, 24);
    CHECK_EQ_U64(t, g_seen.calls, 1);
}

static void t_slice_is_null_without_env_or_callback(ctest_t *t) {
    club_env_t env = spy_env();
    env.slices.slice = NULL;
    CHECK(t, club_slice(NULL, 0) == NULL);
    CHECK(t, club_slice(&env, 0) == NULL);
    CHECK_EQ_U64(t, g_seen.calls, 0);
}

static void t_submit_passes_every_argument_and_returns_the_callback_result(ctest_t *t) {
    club_env_t env = spy_env();
    ev_t command, facts[2];
    size_t n = 0;
    memset(&command, 0, sizeof command);
    CHECK_EQ_U64(t, club_submit(&env, &command, facts, 2, &n), CLUB_SUBMIT_TOO_MANY_FACTS);
    CHECK(t, g_seen.ctx == &g_ctx_marker);
    CHECK(t, g_seen.command == &command);
    CHECK(t, g_seen.facts == facts);
    CHECK_EQ_U64(t, g_seen.cap, 2);
    CHECK(t, g_seen.n_facts == &n);
    CHECK_EQ_U64(t, n, 3);
}

static void t_submit_passes_null_arguments_through_unchanged(ctest_t *t) {
    club_env_t env = spy_env();
    CHECK_EQ_U64(t, club_submit(&env, NULL, NULL, 0, NULL), CLUB_SUBMIT_TOO_MANY_FACTS);
    CHECK(t, g_seen.command == NULL);
    CHECK(t, g_seen.n_facts == NULL);
    CHECK_EQ_U64(t, g_seen.calls, 1);
}

static void t_submit_without_env_or_callback_fails_and_zeroes_n_facts(ctest_t *t) {
    club_env_t env = spy_env();
    ev_t command;
    size_t n = 9;
    memset(&command, 0, sizeof command);
    env.sink.submit = NULL;
    CHECK_EQ_U64(t, club_submit(NULL, &command, NULL, 0, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, 0);
    n = 9;
    CHECK_EQ_U64(t, club_submit(&env, &command, NULL, 0, &n), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, n, 0);
    CHECK_EQ_U64(t, club_submit(NULL, &command, NULL, 0, NULL), CLUB_SUBMIT_FAILED);
    CHECK_EQ_U64(t, g_seen.calls, 0);
}

static bool root_row_is(size_t i, uint16_t id, uint8_t cls, size_t payload) {
    const ev_type_t *row = &club_root_types[i];
    return row->id == id && row->cls == cls && row->payload == payload && row->ver == 1;
}

static void t_root_types_are_five_rows_and_only_called_is_durable(ctest_t *t) {
    CHECK_EQ_U64(t, club_root_n_types, 5);
    CHECK(t, ev_table_check(club_root_types, club_root_n_types));
    CHECK(t, root_row_is(0, CLUB_TICK, EV_EPHEMERAL, sizeof(club_tick_t)));
    CHECK(t, root_row_is(1, CLUB_SYNC_NOW, EV_EPHEMERAL, sizeof(club_sync_now_t)));
    CHECK(t, root_row_is(2, CLUB_NET_DONE, EV_EPHEMERAL, sizeof(club_net_done_t)));
    CHECK(t, root_row_is(3, CLUB_CALLED, EV_DURABLE, sizeof(club_called_t)));
    CHECK(t, root_row_is(4, CLUB_NET_WANTED, EV_EPHEMERAL, sizeof(club_net_wanted_t)));
}

CTEST_SUITE("kit_env",
    {"slice_passes_ctx_and_id_and_returns_the_callback_answer",
     t_slice_passes_ctx_and_id_and_returns_the_callback_answer},
    {"slice_is_null_without_env_or_callback", t_slice_is_null_without_env_or_callback},
    {"submit_passes_every_argument_and_returns_the_callback_result",
     t_submit_passes_every_argument_and_returns_the_callback_result},
    {"submit_passes_null_arguments_through_unchanged", t_submit_passes_null_arguments_through_unchanged},
    {"submit_without_env_or_callback_fails_and_zeroes_n_facts",
     t_submit_without_env_or_callback_fails_and_zeroes_n_facts},
    {"root_types_are_five_rows_and_only_called_is_durable", t_root_types_are_five_rows_and_only_called_is_durable})
