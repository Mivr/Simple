#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/viva/viva_sync/tests/viva_sync_bench.h"

enum { HTTP_TOO_MANY = 429, QUIET_S = 100000, TITLE_BYTES = 17 };

static const char failing_title[] = "Viva sync failing";

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return viva_sync_bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

viva_arg viva_sync_bench_arg(int64_t now_s) {
    viva_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now_s;
    return arg;
}

viva_done viva_sync_bench_done(uint8_t answer, uint8_t flags, uint32_t rows) {
    viva_done done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    done.flags = flags;
    done.rows = rows;
    return done;
}

viva_done_token bench_token(uint32_t expires_in_s) {
    viva_done_token token;
    memset(&token, 0, sizeof token);
    token.expires_in_s = expires_in_s;
    token.answer = VIVA_ANSWER_TOKEN;
    return token;
}

bool bench_started(uint32_t call, uint16_t operation, const viva_arg *arg) {
    viva_started started;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.operation = operation;
    memcpy(started.arg, arg, sizeof started.arg);
    return folded(VIVA_STARTED, &started, sizeof started);
}

bool viva_sync_bench_in_flight(uint16_t operation, const viva_arg *arg) {
    uint32_t call = viva_sync_bench_sync()->call;
    return bench_started(call == UINT32_MAX ? 1u : call + 1u, operation, arg);
}

bool bench_call(uint16_t operation) {
    viva_arg arg = viva_sync_bench_arg(bench_now());
    arg.page = operation == VIVA_OP_ACCOUNT_TXNS ? 1u : 0u;
    return viva_sync_bench_in_flight(operation, &arg);
}

bool bench_ended(const viva_ended *ended) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = ended->call;
    done.service = VIVA_SYNC_SERVICE;
    done.operation = ended->operation;
    done.outcome = ended->outcome;
    done.attempts = 1;
    if (ended->note != VIVA_NOTE_GIVEN_UP && !folded(VIVA_OUTCALL_DONE, &done, sizeof done)) return false;
    return folded(VIVA_ENDED, ended, sizeof *ended);
}

viva_ended bench_ending(uint8_t note, uint8_t outcome, const void *done) {
    viva_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = viva_sync_bench_sync()->call;
    ended.operation = viva_sync_bench_sync()->operation != 0 ? viva_sync_bench_sync()->operation : (uint16_t)VIVA_OP_WALLETS;
    ended.note = note;
    ended.outcome = outcome;
    if (done != NULL) memcpy(ended.done, done, sizeof ended.done);
    return ended;
}

bool viva_sync_bench_finish(const viva_done *done, uint8_t outcome) {
    viva_ended ended = bench_ending(VIVA_NOTE_NONE, outcome, done);
    return bench_ended(&ended);
}

bool bench_finish_rows(uint32_t rows) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_DATA, 0, rows);
    return viva_sync_bench_finish(&done, OUTCALL_OUTCOME_OK);
}

bool bench_limited(uint16_t retry_after_s) {
    viva_done done = viva_sync_bench_done(VIVA_ANSWER_HTTP_ERROR, 0, 0);
    viva_ended ended = bench_ending(VIVA_NOTE_NONE, OUTCALL_OUTCOME_LIMITED, &done);
    ended.http_status = HTTP_TOO_MANY;
    ended.retry_after_s = retry_after_s;
    return bench_ended(&ended);
}

outcall_done bench_outcall_done(uint8_t outcome, const void *done) {
    outcall_done answer;
    memset(&answer, 0, sizeof answer);
    answer.call = viva_sync_bench_sync()->call;
    answer.service = VIVA_SYNC_SERVICE;
    answer.operation = viva_sync_bench_sync()->operation;
    answer.outcome = outcome;
    answer.attempts = 1;
    if (done != NULL) memcpy(answer.done_arg, done, sizeof answer.done_arg);
    return answer;
}

evtest_rc bench_answer(uint8_t outcome, const void *done) {
    outcall_done answer = bench_outcall_done(outcome, done);
    return viva_sync_bench_step(VIVA_OUTCALL_DONE, &answer, sizeof answer, false);
}

bool bench_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    return viva_sync_bench_step(VIVA_CLOCK_TICK, &tick, sizeof tick, false) == EVTEST_OK;
}

evtest_rc viva_sync_bench_tick_deliver(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    return viva_sync_bench_deliver(VIVA_CLOCK_TICK, &tick, sizeof tick, false);
}

bool viva_sync_bench_ticks(uint32_t count) {
    bool all = true;
    for (uint32_t index = 0; index < count; index++) {
        viva_sync_bench_at(bench_now() + 1);
        all = bench_tick(0) && all;
    }
    return all;
}

bool bench_run_wanted(uint8_t adapter) {
    sync_run_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = adapter;
    return folded(BENCH_RUN_WANTED, &wanted, sizeof wanted);
}

bool bench_pull_again(uint16_t operation, const viva_arg *arg) {
    viva_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = operation;
    memcpy(again.arg, arg, sizeof again.arg);
    return folded(VIVA_PULL_AGAIN, &again, sizeof again);
}

static void quiet(viva_sync_sync *image) {
    for (uint32_t count = VIVA_SYNC_COUNT_WALLETS; count <= VIVA_SYNC_COUNT_PASS_IDLE; count++) {
        image->left_s[count] = QUIET_S;
    }
    image->left_s[VIVA_SYNC_COUNT_TOKEN] = QUIET_S;
}

bool viva_sync_bench_quiet(void) {
    return bench_edit(quiet);
}

viva_started bench_chosen(void) {
    viva_started started;
    memset(&started, 0, sizeof started);
    if (!viva_sync_bench_output(VIVA_STARTED, &started, sizeof started)) started.operation = VIVA_OP_NONE;
    return started;
}

static uint32_t aged(const viva_sync_sync *sync, uint32_t count, uint32_t seconds) {
    uint32_t passed = seconds > 0 ? seconds - 1u : 0u;
    if ((sync->fresh & (1u << count)) != 0u && passed > 0) passed--;
    return sync->left_s[count] > passed ? sync->left_s[count] - passed : 0u;
}

bool bench_pick_in(uint32_t seconds, viva_started *started) {
    static viva_sync_sync image;
    viva_sync_world world = {.money = viva_sync_bench_money(), .venue = viva_sync_bench_venue(), .now_utc = bench_now() + seconds};
    viva_sync_clock clock = {.now_utc = bench_now() + seconds, .step_s = 1};
    image = *viva_sync_bench_sync();
    for (uint32_t count = 0; count < VIVA_SYNC_COUNTS; count++) image.left_s[count] = aged(viva_sync_bench_sync(), count, seconds);
    image.fresh = 0;
    return viva_sync_pick(&image, &world, &clock, started);
}

uint16_t bench_picked_in(uint32_t seconds) {
    viva_started started;
    return bench_pick_in(seconds, &started) ? started.operation : (uint16_t)VIVA_OP_NONE;
}

evtest_rc viva_sync_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 40, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = OUTSIDE_FOREIGN_NOTIFY_RAISE, .emit_kind = 9,
                               .origin_system = origin_system};
    return viva_sync_bench_step(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, false);
}

evtest_rc viva_sync_bench_opened(int32_t night) {
    struct {
        notify_opened head;
        char title[TITLE_BYTES];
    } opened;
    memset(&opened, 0, sizeof opened);
    opened.head.kind = VIVA_NOTIFY_ADAPTER_FAILING;
    opened.head.title_bytes = TITLE_BYTES;
    viva_sync_failing_subject(night, opened.head.subject);
    memcpy(opened.title, failing_title, TITLE_BYTES);
    return viva_sync_bench_fold(OUTSIDE_FOREIGN_NOTIFY_OPENED, &opened, sizeof opened.head + TITLE_BYTES, false);
}

evtest_rc viva_sync_bench_rejected(int32_t night) {
    notify_rejected rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.notification = 0;
    rejected.kind = VIVA_NOTIFY_ADAPTER_FAILING;
    rejected.reason = 1;
    viva_sync_failing_subject(night, rejected.subject);
    return viva_sync_bench_fold(OUTSIDE_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, false);
}
