#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_bench.h"

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return d1_sync_bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

void d1_sync_bench_id(uint8_t tag, uint8_t identity[D1_ID_BYTES]) {
    memset(identity, 0, D1_ID_BYTES);
    identity[0] = 0x5A;
    identity[1] = tag;
    identity[6] = 0x40;
    identity[8] = 0x80;
    identity[15] = (uint8_t)(tag ^ 0x3Cu);
}

d1_arg_page bench_page_arg(uint16_t page, uint8_t flags) {
    d1_arg_page arg;
    memset(&arg, 0, sizeof arg);
    arg.page = page;
    arg.flags = flags;
    return arg;
}

d1_arg_changed bench_changed_arg(int64_t from_ms, uint16_t page) {
    d1_arg_changed arg;
    memset(&arg, 0, sizeof arg);
    arg.from_ms = from_ms;
    arg.page = page;
    return arg;
}

d1_arg_change bench_change_arg(uint32_t change, uint8_t rounds) {
    d1_arg_change arg;
    memset(&arg, 0, sizeof arg);
    arg.change = change;
    arg.rounds = rounds;
    arg.kind = RESERVATIONS_KIND_UPDATE;
    arg.fields = RESERVATIONS_CHANGE_PARTY;
    arg.party = 3;
    d1_sync_bench_id(1, arg.resv);
    return arg;
}

d1_done_page bench_page_done(uint8_t verdict, uint16_t rows, uint8_t tag) {
    d1_done_page done;
    memset(&done, 0, sizeof done);
    done.verdict = verdict;
    done.rows = rows;
    done.flags = D1_PAGE_GAPS_OK | D1_PAGE_ISSUED_ANY;
    d1_sync_bench_id(tag, done.last_row);
    d1_sync_bench_id(tag, done.last_issued);
    return done;
}

d1_done_changed bench_changed_done(uint16_t rows, int64_t last_ms, uint8_t tag) {
    d1_done_changed done;
    memset(&done, 0, sizeof done);
    done.verdict = D1_DONE_ROWS;
    done.rows = rows;
    done.last_ms = last_ms;
    d1_sync_bench_id(tag, done.last_id);
    return done;
}

d1_done_change bench_change_done(uint8_t verdict, uint32_t change) {
    d1_done_change done;
    memset(&done, 0, sizeof done);
    done.verdict = verdict;
    done.change = change;
    return done;
}

bool d1_sync_bench_started(uint32_t call, uint16_t operation, const void *arg) {
    d1_started started;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.operation = operation;
    if (arg != NULL) memcpy(started.arg, arg, sizeof started.arg);
    return folded(D1_STARTED, &started, sizeof started);
}

bool bench_open_call(uint16_t operation, const void *arg) {
    uint32_t call = d1_sync_bench_sync()->call;
    return d1_sync_bench_started(call == UINT32_MAX ? 1u : call + 1u, operation, arg);
}

d1_ended d1_sync_bench_ending(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *done) {
    d1_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = d1_sync_bench_sync()->call;
    ended.operation = d1_sync_bench_sync()->operation;
    ended.outcome = outcome;
    ended.http_status = http_status;
    ended.retry_after_s = retry_after_s;
    if (done != NULL) memcpy(ended.done, done, sizeof ended.done);
    return ended;
}

bool bench_end(uint8_t outcome, uint16_t http_status, uint16_t retry_after_s, const void *done) {
    d1_ended ended = d1_sync_bench_ending(outcome, http_status, retry_after_s, done);
    return folded(D1_ENDED, &ended, sizeof ended);
}

outcall_done d1_sync_bench_outcall_done(uint8_t outcome, const void *done) {
    outcall_done answer;
    memset(&answer, 0, sizeof answer);
    answer.call = d1_sync_bench_sync()->call;
    answer.service = D1_SYNC_SERVICE;
    answer.operation = d1_sync_bench_sync()->operation;
    answer.outcome = outcome;
    answer.attempts = 1;
    answer.http_status = outcome == OUTCALL_OUTCOME_OK ? (uint16_t)HTTP_OK : 0u;
    if (done != NULL) memcpy(answer.done_arg, done, sizeof answer.done_arg);
    return answer;
}

evtest_rc d1_sync_bench_answer(uint8_t outcome, const void *done) {
    outcall_done answer = d1_sync_bench_outcall_done(outcome, done);
    return d1_sync_bench_step(D1_OUTCALL_DONE, &answer, sizeof answer, false);
}

bool d1_sync_bench_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    return d1_sync_bench_step(D1_CLOCK_TICK, &tick, sizeof tick, false) == EVTEST_OK;
}

evtest_rc d1_sync_bench_tick_deliver(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    return d1_sync_bench_deliver(D1_CLOCK_TICK, &tick, sizeof tick, false);
}

bool d1_sync_bench_run_wanted(uint8_t adapter) {
    sync_run_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = adapter;
    return folded(BENCH_RUN_WANTED, &wanted, sizeof wanted);
}

bool d1_sync_bench_pull_again(uint16_t operation, const void *arg) {
    d1_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = operation;
    if (arg != NULL) memcpy(again.arg, arg, sizeof again.arg);
    return folded(D1_PULL_AGAIN, &again, sizeof again);
}

bool bench_unsure(uint32_t change) {
    d1_unsure unsure = {.change = change};
    return folded(D1_UNSURE, &unsure, sizeof unsure);
}

bool d1_sync_bench_quiet(void) {
    static d1_sync_sync image;
    image = *d1_sync_bench_sync();
    for (uint32_t stream = 0; stream < D1_SYNC_STREAMS; stream++) {
        image.left_s[D1_SYNC_COUNT_DUE + stream] = BENCH_FAR;
    }
    image.configured = 1;
    return d1_sync_bench_preset(&image);
}

d1_started d1_sync_bench_chosen(void) {
    d1_started started;
    memset(&started, 0, sizeof started);
    if (!d1_sync_bench_output(D1_STARTED, &started, sizeof started)) started.operation = 0;
    return started;
}

uint16_t bench_next_operation(void) {
    if (d1_sync_bench_tick_deliver(0) != EVTEST_OK) return UINT16_MAX;
    return d1_sync_bench_chosen().operation;
}
