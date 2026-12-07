#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_bench.h"

enum { HTTP_TOO_MANY = 429, QUIET_S = 100000 };

static bool folded(uint16_t kind, const void *bytes, uint32_t length) {
    return bench_fold(kind, bytes, length, false) == EVTEST_OK;
}

icash_arg bench_arg(int64_t now_s, uint32_t offset) {
    icash_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now_s;
    arg.offset = offset;
    return arg;
}

icash_done bench_done(uint8_t answer, uint8_t flags, uint32_t rows) {
    icash_done done;
    memset(&done, 0, sizeof done);
    done.answer = answer;
    done.flags = flags;
    done.rows = rows;
    return done;
}

bool icash_sync_bench_started(uint32_t call, uint16_t operation, const icash_arg *arg) {
    icash_started started;
    memset(&started, 0, sizeof started);
    started.call = call;
    started.operation = operation;
    memcpy(started.arg, arg, sizeof started.arg);
    return folded(ICASH_STARTED, &started, sizeof started);
}

bool bench_in_flight(uint16_t operation, const icash_arg *arg) {
    uint32_t call = bench_sync()->call;
    return icash_sync_bench_started(call == UINT32_MAX ? 1u : call + 1u, operation, arg);
}

bool icash_sync_bench_ended(const icash_ended *ended) {
    return folded(ICASH_ENDED, ended, sizeof *ended);
}

icash_ended icash_sync_bench_ending(uint8_t note, uint8_t outcome, const icash_done *done) {
    icash_ended ended;
    memset(&ended, 0, sizeof ended);
    ended.call = bench_sync()->call;
    ended.operation = bench_sync()->operation != 0 ? bench_sync()->operation : (uint16_t)ICASH_OP_ITEMS;
    ended.note = note;
    ended.outcome = outcome;
    if (done != NULL) memcpy(ended.done, done, sizeof ended.done);
    return ended;
}

bool bench_finish(const icash_done *done, uint8_t outcome) {
    icash_ended ended = icash_sync_bench_ending(ICASH_NOTE_NONE, outcome, done);
    return icash_sync_bench_ended(&ended);
}

bool icash_sync_bench_limited(uint16_t retry_after_s) {
    icash_done done = bench_done(ICASH_ANSWER_HTTP_ERROR, 0, 0);
    icash_ended ended = icash_sync_bench_ending(ICASH_NOTE_NONE, OUTCALL_OUTCOME_LIMITED, &done);
    ended.http_status = HTTP_TOO_MANY;
    ended.retry_after_s = retry_after_s;
    return icash_sync_bench_ended(&ended);
}

outcall_done icash_sync_bench_outcall_done(uint8_t outcome, const icash_done *done) {
    outcall_done answer;
    memset(&answer, 0, sizeof answer);
    answer.call = bench_sync()->call;
    answer.service = ICASH_SYNC_SERVICE;
    answer.operation = bench_sync()->operation;
    answer.outcome = outcome;
    answer.attempts = 1;
    if (done != NULL) memcpy(answer.done_arg, done, sizeof answer.done_arg);
    return answer;
}

evtest_rc icash_sync_bench_answer(uint8_t outcome, const icash_done *done) {
    outcall_done answer = icash_sync_bench_outcall_done(outcome, done);
    return icash_sync_bench_step(ICASH_OUTCALL_DONE, &answer, sizeof answer, false);
}

bool icash_sync_bench_tick(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    return icash_sync_bench_step(ICASH_CLOCK_TICK, &tick, sizeof tick, false) == EVTEST_OK;
}

evtest_rc bench_tick_deliver(uint32_t missed) {
    clock_tick tick = {.missed = missed};
    return bench_deliver(ICASH_CLOCK_TICK, &tick, sizeof tick, false);
}

icash_listed bench_listed(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t flags) {
    icash_listed listed;
    memset(&listed, 0, sizeof listed);
    listed.listing = listing;
    listed.count = count;
    listed.flags = flags;
    if (ids != NULL && count <= ICASH_LISTED_IDS) memcpy(listed.ids, ids, count * sizeof ids[0]);
    return listed;
}

bool bench_queued(uint8_t listing, const uint32_t *ids, uint8_t count, uint8_t overflow) {
    icash_queued queued;
    memset(&queued, 0, sizeof queued);
    queued.listing = listing;
    queued.count = count;
    queued.overflow = overflow;
    if (ids != NULL && count <= ICASH_LISTED_IDS) memcpy(queued.ids, ids, count * sizeof ids[0]);
    return folded(ICASH_QUEUED, &queued, sizeof queued);
}

bool icash_sync_bench_run_wanted(uint8_t adapter) {
    sync_run_wanted wanted;
    memset(&wanted, 0, sizeof wanted);
    wanted.adapter = adapter;
    return folded(BENCH_RUN_WANTED, &wanted, sizeof wanted);
}

bool icash_sync_bench_pull_again(uint16_t operation, const icash_arg *arg) {
    icash_pull_again again;
    memset(&again, 0, sizeof again);
    again.operation = operation;
    memcpy(again.arg, arg, sizeof again.arg);
    return folded(ICASH_PULL_AGAIN, &again, sizeof again);
}

bool bench_refusal_text(uint32_t call, const char *reason) {
    icash_refusal_text text;
    size_t length = strlen(reason);
    memset(&text, 0, sizeof text);
    text.call = call;
    memcpy(text.reason, reason, length < sizeof text.reason ? length : sizeof text.reason);
    return folded(ICASH_REFUSAL_TEXT, &text, sizeof text);
}

bool icash_sync_bench_unsure(uint32_t change, uint16_t operation) {
    icash_unsure unsure = {.change = change, .operation = operation};
    return folded(ICASH_UNSURE, &unsure, sizeof unsure);
}

bool bench_quiet(void) {
    static icash_sync_sync image;
    image = *bench_sync();
    image.left_s[ICASH_SYNC_COUNT_PULL] = QUIET_S;
    image.left_s[ICASH_SYNC_COUNT_PASS_RUNNING] = QUIET_S;
    image.left_s[ICASH_SYNC_COUNT_PASS_IDLE] = QUIET_S;
    image.left_s[ICASH_SYNC_COUNT_DELETED] = QUIET_S;
    image.left_s[ICASH_SYNC_COUNT_OPEN] = QUIET_S;
    image.pulled = 1;
    return bench_preset(&image);
}

icash_started icash_sync_bench_chosen(void) {
    icash_started started;
    memset(&started, 0, sizeof started);
    if (!bench_output(ICASH_STARTED, &started, sizeof started)) started.operation = 0;
    return started;
}
