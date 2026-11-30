#include <string.h>

#include "ctest/ctest.h"
#include "systems/club/icash/icashsync/tests/syncfx.h"

static icash_slice_t *sync_slice(void) {
    return &sfx_world.sync;
}

static uint8_t react_tick(int64_t now) {
    ev_t tick = sfx_tick(now);
    return sfx_react(&tick);
}

static void t_a_tick_without_a_time_does_nothing(ctest_t *t) {
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, 1, SFX_KEY, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, react_tick(0), 0);
    CHECK_EQ_U64(t, react_tick(-30), 0);
}

static void t_a_first_tick_counts_then_starts_and_wants_one_call(ctest_t *t) {
    const uint16_t order[] = {ICASH_COUNTS, ICASH_STARTED, CLUB_NET_WANTED};
    icash_counts_t counts;
    icash_started_t started;
    club_net_wanted_t wanted;
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, 1, SFX_KEY, POS_CHANGE_ADD);
    CHECK_EQ_U64(t, react_tick(SFX_EVENING), 3);
    CHECK(t, sfx_emitted_types(order, 3));
    memcpy(&counts, sfx_out.ev[0].p.b, sizeof counts);
    memcpy(&started, sfx_out.ev[1].p.b, sizeof started);
    memcpy(&wanted, sfx_out.ev[2].p.b, sizeof wanted);
    CHECK_EQ_U64(t, counts.waiting, 1);
    CHECK_EQ_U64(t, counts.failed, 0);
    CHECK_EQ_U64(t, started.call, 1);
    CHECK_EQ_U64(t, started.op, ICASH_OP_GROUPS);
    CHECK_EQ_I64(t, started.arg.now_utc, SFX_EVENING);
    CHECK_EQ_U64(t, wanted.call, 1);
    CHECK_EQ_U64(t, wanted.op, ICASH_OP_GROUPS);
    CHECK_EQ_U64(t, wanted.adapter, CLUB_ADAPTER_ICASH);
    CHECK_EQ_U64(t, wanted.deadline_ms, ICASH_DEADLINE_LIST_MS);
    CHECK_EQ_MEM(t, wanted.arg, sizeof wanted.arg, &started.arg, sizeof started.arg);
}

static void t_counts_are_sent_only_when_they_change(ctest_t *t) {
    ev_t tick = sfx_tick(SFX_EVENING);
    sfx_reset();
    sfx_pos_change(SFX_CHANGE, 1, SFX_KEY, POS_CHANGE_ADD);
    (void)sfx_step(&tick);
    CHECK_EQ_U64(t, sync_slice()->waiting, 1);
    tick = sfx_tick(SFX_EVENING + 1);
    CHECK_EQ_U64(t, sfx_react(&tick), 0);
    sfx_pos_change_failed(SFX_CHANGE);
    CHECK_EQ_U64(t, sfx_react(&tick), 1);
    CHECK(t, sfx_find(ICASH_COUNTS) != NULL);
}

static void t_a_call_without_an_answer_for_a_minute_is_given_up(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    icash_ended_t ended;
    sfx_reset();
    sfx_in_flight(ICASH_OP_RECEIPT, &arg);
    CHECK_EQ_U64(t, react_tick(SFX_EVENING + 59), 0);
    CHECK_EQ_U64(t, react_tick(SFX_EVENING + 60), 1);
    CHECK(t, sfx_find(ICASH_ENDED) != NULL);
    memcpy(&ended, sfx_out.ev[0].p.b, sizeof ended);
    CHECK_EQ_U64(t, ended.call, 1);
    CHECK_EQ_U64(t, ended.op, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(t, ended.note, ICASH_NOTE_GIVEN_UP);
    CHECK_EQ_U64(t, ended.outcome, CLUB_NET_TIMEOUT);
    CHECK_EQ_U64(t, ended.http_status, 0);
    CHECK_EQ_I64(t, ended.now_utc, SFX_EVENING + 60);
}

static void t_a_tick_with_nothing_to_do_emits_nothing(ctest_t *t) {
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    CHECK_EQ_U64(t, react_tick(SFX_EVENING), 0);
}

static void t_a_detail_call_has_the_short_deadline(ctest_t *t) {
    const uint32_t receipt = 990;
    ev_t queued = sfx_queued(ICASH_PASS_COMPLETED, &receipt, 1, 0);
    club_net_wanted_t wanted;
    sfx_reset();
    sfx_quiet(SFX_EVENING);
    sfx_fold(&queued);
    CHECK_EQ_U64(t, react_tick(SFX_EVENING), 2);
    memcpy(&wanted, sfx_out.ev[1].p.b, sizeof wanted);
    CHECK_EQ_U64(t, wanted.op, ICASH_OP_RECEIPT);
    CHECK_EQ_U64(t, wanted.deadline_ms, ICASH_DEADLINE_MS);
}

static void t_sync_now_for_this_adapter_is_one_signal_and_twice_is_once(ctest_t *t) {
    ev_t now = sfx_sync_now(CLUB_ADAPTER_ICASH);
    sfx_reset();
    CHECK_EQ_U64(t, sfx_step(&now), 1);
    CHECK(t, sfx_find(ICASH_SYNC_REQUESTED) != NULL);
    CHECK_EQ_U64(t, sfx_step(&now), 0);
    now = sfx_sync_now(CLUB_ADAPTER_D1);
    sfx_reset();
    CHECK_EQ_U64(t, sfx_react(&now), 0);
}

static void t_sync_now_clears_a_back_off_or_a_config_wait_but_not_a_rate_limit(ctest_t *t) {
    ev_t now = sfx_sync_now(CLUB_ADAPTER_ICASH);
    sfx_reset();
    CHECK_EQ_U64(t, sfx_step(&now), 1);
    sync_slice()->retry_at_utc = SFX_EVENING;
    sync_slice()->last_outcome = CLUB_NET_LIMITED;
    CHECK_EQ_U64(t, sfx_react(&now), 0);
    sync_slice()->last_outcome = CLUB_NET_TIMEOUT;
    CHECK_EQ_U64(t, sfx_react(&now), 1);
    sync_slice()->retry_at_utc = 0;
    sync_slice()->config_retry_utc = SFX_EVENING;
    CHECK_EQ_U64(t, sfx_react(&now), 1);
}

static void t_an_answer_to_the_call_in_flight_becomes_ended(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t done = sfx_limited_done(1, ICASH_OP_COMPLETED, 30, SFX_EVENING + 2);
    icash_ended_t ended;
    sfx_reset();
    sfx_in_flight(ICASH_OP_COMPLETED, &arg);
    CHECK_EQ_U64(t, sfx_react(&done), 1);
    memcpy(&ended, sfx_out.ev[0].p.b, sizeof ended);
    CHECK_EQ_U64(t, sfx_out.ev[0].h.type, ICASH_ENDED);
    CHECK_EQ_U64(t, ended.call, 1);
    CHECK_EQ_U64(t, ended.op, ICASH_OP_COMPLETED);
    CHECK_EQ_U64(t, ended.note, ICASH_NOTE_NONE);
    CHECK_EQ_U64(t, ended.outcome, CLUB_NET_LIMITED);
    CHECK_EQ_U64(t, ended.http_status, 429);
    CHECK_EQ_U64(t, ended.retry_after_s, 30);
    CHECK_EQ_I64(t, ended.now_utc, SFX_EVENING + 2);
    CHECK_EQ_U64(t, ended.done.answer, ICASH_ANSWER_HTTP_ERROR);
}

static void t_answers_to_no_call_another_call_or_another_adapter_are_ignored(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t done = sfx_net_done(1, ICASH_OP_ITEMS, CLUB_NET_OK, 200, NULL, SFX_EVENING);
    club_net_done_t net;
    sfx_reset();
    CHECK_EQ_U64(t, sfx_react(&done), 0);
    sfx_in_flight(ICASH_OP_ITEMS, &arg);
    done = sfx_net_done(2, ICASH_OP_ITEMS, CLUB_NET_OK, 200, NULL, SFX_EVENING);
    CHECK_EQ_U64(t, sfx_react(&done), 0);
    done = sfx_net_done(1, ICASH_OP_ITEMS, CLUB_NET_OK, 200, NULL, SFX_EVENING);
    memcpy(&net, done.p.b, sizeof net);
    net.adapter = CLUB_ADAPTER_D1;
    memcpy(done.p.b, &net, sizeof net);
    CHECK_EQ_U64(t, sfx_react(&done), 0);
}

static uint8_t note_for_refusal(uint16_t op, uint32_t rev, uint16_t http, uint8_t outcome) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    ev_t done;
    icash_ended_t ended;
    sfx_world.sync.op = 0;
    arg.id = SFX_CHANGE;
    arg.rev = rev;
    sfx_in_flight(op, &arg);
    done = sfx_net_done(sfx_world.sync.call, op, outcome, http, NULL, SFX_EVENING + 1);
    if (sfx_react(&done) != 1) return 0xFF;
    memcpy(&ended, sfx_out.ev[0].p.b, sizeof ended);
    return ended.note;
}

static void t_a_refused_build_of_a_push_that_moved_on_is_stale(ctest_t *t) {
    sfx_reset();
    sfx_pos_item(SFX_KEY, SFX_POS_ID);
    sfx_pos_change(SFX_CHANGE, SFX_REV, SFX_KEY, POS_CHANGE_UPDATE);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_UPDATE, SFX_REV - 1u, 0, CLUB_NET_REFUSED), ICASH_NOTE_STALE);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_ADD, SFX_REV, 0, CLUB_NET_REFUSED), ICASH_NOTE_STALE);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_UPDATE, SFX_REV, 0, CLUB_NET_REFUSED), ICASH_NOTE_NOT_CONFIGURED);
    sfx_pos_change_failed(SFX_CHANGE);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_UPDATE, SFX_REV, 0, CLUB_NET_REFUSED), ICASH_NOTE_STALE);
    sfx_pos_change_done(SFX_CHANGE, SFX_KEY, SFX_POS_ID);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_UPDATE, SFX_REV, 0, CLUB_NET_REFUSED), ICASH_NOTE_STALE);
}

static void t_other_refusals_read_as_not_configured_or_as_answers(ctest_t *t) {
    icash_arg_t arg = sfx_arg(SFX_EVENING, 0);
    icash_done_t answer = sfx_done(ICASH_ANSWER_API_ERROR, 0, 0);
    ev_t done;
    sfx_reset();
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_ITEMS, 0, 0, CLUB_NET_REFUSED), ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_ITEMS, 0, 0, CLUB_NET_NOT_CONFIGURED), ICASH_NOTE_NOT_CONFIGURED);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_ITEMS, 0, 200, CLUB_NET_REFUSED), ICASH_NOTE_NONE);
    CHECK_EQ_U64(t, note_for_refusal(ICASH_OP_ITEMS, 0, 0, CLUB_NET_TIMEOUT), ICASH_NOTE_NONE);
    sfx_world.sync.op = 0;
    sfx_in_flight(ICASH_OP_OPEN, &arg);
    done = sfx_net_done(sfx_world.sync.call, ICASH_OP_OPEN, CLUB_NET_REFUSED, 0, &answer, SFX_EVENING);
    CHECK_EQ_U64(t, sfx_react(&done), 1);
    CHECK_EQ_U64(t, sfx_out.ev[0].p.b[offsetof(icash_ended_t, note)], ICASH_NOTE_NONE);
}

static uint8_t react_listed(const icash_listed_t *listed) {
    ev_t event = sfx_listed(ICASH_PASS_COMPLETED, NULL, 0, 0, 0);
    memcpy(event.p.b, listed, sizeof *listed);
    return sfx_react(&event);
}

static bool rejected(const icash_listed_t *listed) {
    icash_rejected_t payload;
    if (react_listed(listed) != 1 || sfx_out.ev[0].h.type != ICASH_REJECTED) return false;
    memcpy(&payload, sfx_out.ev[0].p.b, sizeof payload);
    return payload.command == ICASH_LISTED && payload.reason == ICASH_REJECT_BAD_COMMAND;
}

static icash_listed_t good_listed(void) {
    icash_listed_t listed;
    memset(&listed, 0, sizeof listed);
    listed.pass = ICASH_PASS_COMPLETED;
    listed.n = 2;
    listed.ids[0] = 300;
    listed.ids[1] = 301;
    return listed;
}

static void t_a_bad_listing_is_rejected_for_each_reason(ctest_t *t) {
    icash_listed_t listed = good_listed();
    sfx_reset();
    CHECK(t, !rejected(&listed));
    listed.pass = 3;
    CHECK(t, rejected(&listed));
    listed = good_listed();
    listed.n = 17;
    CHECK(t, rejected(&listed));
    listed = good_listed();
    listed.ids[1] = 0;
    CHECK(t, rejected(&listed));
    listed = good_listed();
    listed.ids[5] = 9;
    CHECK(t, rejected(&listed));
    listed = good_listed();
    listed.reserved = 1;
    CHECK(t, rejected(&listed));
    listed = good_listed();
    listed.flags = 4;
    CHECK(t, rejected(&listed));
}

static void t_a_listing_of_another_version_is_ignored(ctest_t *t) {
    ev_t event = sfx_listed(9, NULL, 0, 0, 0);
    sfx_reset();
    event.h.ver = 2;
    CHECK_EQ_U64(t, sfx_react(&event), 0);
}

static void t_a_completed_listing_queues_what_needs_a_fetch(ctest_t *t) {
    const uint32_t ids[] = {300, 301, 302, 301};
    ev_t listed = sfx_listed(ICASH_PASS_COMPLETED, ids, 4, 0, ICASH_LISTED_END);
    icash_queued_t queued;
    sfx_reset();
    sfx_sales_receipt(301, SALES_STATUS_COMPLETE, SFX_EVENING);
    CHECK_EQ_U64(t, sfx_react(&listed), 1);
    memcpy(&queued, sfx_out.ev[0].p.b, sizeof queued);
    CHECK_EQ_U64(t, queued.pass, ICASH_PASS_COMPLETED);
    CHECK_EQ_U64(t, queued.n, 2);
    CHECK_EQ_U64(t, queued.ids[0], 300);
    CHECK_EQ_U64(t, queued.ids[1], 302);
    CHECK_EQ_U64(t, queued.overflow, 0);
    listed = sfx_listed(ICASH_PASS_COMPLETED, &ids[1], 1, 0, 0);
    CHECK_EQ_U64(t, sfx_react(&listed), 0);
}

static void t_a_completed_listing_that_does_not_fit_reports_overflow(ctest_t *t) {
    const uint32_t ids[] = {300, 301, 302};
    ev_t listed = sfx_listed(ICASH_PASS_COMPLETED, ids, 3, 0, 0);
    icash_queued_t queued;
    sfx_reset();
    sync_slice()->queue_len = ICASH_QUEUE_CAP - 1u;
    CHECK_EQ_U64(t, sfx_react(&listed), 1);
    memcpy(&queued, sfx_out.ev[0].p.b, sizeof queued);
    CHECK_EQ_U64(t, queued.n, 1);
    CHECK_EQ_U64(t, queued.overflow, 1);
    sync_slice()->queue_len = ICASH_QUEUE_CAP;
    CHECK_EQ_U64(t, sfx_react(&listed), 1);
    memcpy(&queued, sfx_out.ev[0].p.b, sizeof queued);
    CHECK_EQ_U64(t, queued.n, 0);
    CHECK_EQ_U64(t, queued.overflow, 1);
}

static void t_null_arguments_and_unknown_types_emit_nothing(ctest_t *t) {
    const void *slices[4] = {NULL, NULL, NULL, NULL};
    ev_t event = sfx_counts(1, 1);
    rx_emit_t out = {sfx_out.ev, 0, ICASH_MAX_EMIT};
    sfx_reset();
    CHECK_EQ_U64(t, sfx_react(&event), 0);
    event = sfx_tick(SFX_EVENING);
    icash_react(slices, &event, &out);
    icash_react(NULL, &event, &out);
    CHECK_EQ_U64(t, out.n, 0);
}

CTEST_SUITE("icashsync_react",
            {"a_tick_without_a_time_does_nothing", t_a_tick_without_a_time_does_nothing},
            {"a_first_tick_counts_then_starts_and_wants_one_call", t_a_first_tick_counts_then_starts_and_wants_one_call},
            {"counts_are_sent_only_when_they_change", t_counts_are_sent_only_when_they_change},
            {"a_call_without_an_answer_for_a_minute_is_given_up", t_a_call_without_an_answer_for_a_minute_is_given_up},
            {"a_tick_with_nothing_to_do_emits_nothing", t_a_tick_with_nothing_to_do_emits_nothing},
            {"a_detail_call_has_the_short_deadline", t_a_detail_call_has_the_short_deadline},
            {"sync_now_for_this_adapter_is_one_signal_and_twice_is_once",
             t_sync_now_for_this_adapter_is_one_signal_and_twice_is_once},
            {"sync_now_clears_a_back_off_or_config_wait_not_a_rate_limit",
             t_sync_now_clears_a_back_off_or_a_config_wait_but_not_a_rate_limit},
            {"an_answer_to_the_call_in_flight_becomes_ended", t_an_answer_to_the_call_in_flight_becomes_ended},
            {"answers_to_no_call_another_call_or_adapter_are_ignored",
             t_answers_to_no_call_another_call_or_another_adapter_are_ignored},
            {"a_refused_build_of_a_push_that_moved_on_is_stale", t_a_refused_build_of_a_push_that_moved_on_is_stale},
            {"other_refusals_read_as_not_configured_or_as_answers", t_other_refusals_read_as_not_configured_or_as_answers},
            {"a_bad_listing_is_rejected_for_each_reason", t_a_bad_listing_is_rejected_for_each_reason},
            {"a_listing_of_another_version_is_ignored", t_a_listing_of_another_version_is_ignored},
            {"a_completed_listing_queues_what_needs_a_fetch", t_a_completed_listing_queues_what_needs_a_fetch},
            {"a_completed_listing_that_does_not_fit_reports_overflow",
             t_a_completed_listing_that_does_not_fit_reports_overflow},
            {"null_arguments_and_unknown_types_emit_nothing", t_null_arguments_and_unknown_types_emit_nothing})
