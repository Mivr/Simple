#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/d1/d1_sync/tests/d1_sync_fuzz.h"

enum { CALL_BIT = 1, NO_STREAM = D1_SYNC_STREAMS };

static d1_sync_sync expected;

bool d1_sync_fuzz_known(uint16_t operation) {
    return operation >= D1_OP_RESV_CHANGED && operation <= D1_OP_PUSH;
}

bool fuzz_change_op(uint16_t operation) {
    return operation == D1_OP_CHECK || operation == D1_OP_PUSH;
}

uint8_t fuzz_stream_of(uint16_t operation) {
    static const uint8_t streams[] = {NO_STREAM, D1_SYNC_STREAM_RESV_CHANGED, D1_SYNC_STREAM_RESV_ALL,
                                      D1_SYNC_STREAM_RESV_MISSING, D1_SYNC_STREAM_EVENTS, D1_SYNC_STREAM_SERIES};
    return operation < sizeof streams ? streams[operation] : (uint8_t)NO_STREAM;
}

uint32_t d1_sync_fuzz_left_after(const d1_sync_sync *sync, uint32_t count, uint32_t step_s) {
    if (((uint32_t)sync->fresh >> count) & 1u) return sync->left_s[count];
    return sync->left_s[count] > step_s ? sync->left_s[count] - step_s : 0u;
}

void fuzz_set(d1_sync_sync *sync, uint32_t count, uint32_t seconds) {
    sync->left_s[count] = seconds;
    sync->fresh = (uint16_t)(sync->fresh | (1u << count));
}

int64_t fuzz_retry(uint8_t rounds) {
    int64_t wait = D1_SYNC_RETRY_FIRST_S;
    for (uint32_t round = 1; round < rounds; round++) wait = wait * 2 < D1_SYNC_RETRY_MAX_S ? wait * 2 : D1_SYNC_RETRY_MAX_S;
    return wait;
}

int64_t fuzz_wait(uint8_t streak, uint32_t retry_after_s) {
    int64_t asked = retry_after_s < D1_SYNC_RETRY_AFTER_MAX_S ? retry_after_s : D1_SYNC_RETRY_AFTER_MAX_S;
    return asked > fuzz_retry(streak) ? asked : fuzz_retry(streak);
}

static bool same(const d1_sync_sync *after) {
    return memcmp(&expected, after, sizeof expected) == 0;
}

static bool tick_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    uint32_t step = tick.missed == UINT32_MAX ? UINT32_MAX : tick.missed + 1u;
    expected = *before;
    for (uint32_t count = 0; count < D1_SYNC_COUNTS; count++) expected.left_s[count] = d1_sync_fuzz_left_after(before, count, step);
    expected.fresh = 0;
    expected.wake_s = 0;
    return same(after);
}

static bool wake_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    clock_wake wake;
    uint32_t asked;
    memcpy(&wake, payload, sizeof wake);
    asked = wake.after_s > 1u ? wake.after_s : 1u;
    expected = *before;
    if (before->wake_s == 0 || asked < before->wake_s) expected.wake_s = asked;
    return same(after);
}

static bool first_page(uint8_t stream, const uint8_t arg[D1_ARG_BYTES]) {
    d1_arg_page page;
    d1_arg_changed changed;
    d1_arg_missing missing;
    memcpy(&page, arg, sizeof page);
    memcpy(&changed, arg, sizeof changed);
    memcpy(&missing, arg, sizeof missing);
    if (stream == D1_SYNC_STREAM_RESV_CHANGED) return changed.page == 0;
    if (stream == D1_SYNC_STREAM_RESV_MISSING) return missing.from_lowest != 0;
    return page.page == 0;
}

static void start_model(const d1_started *started) {
    uint8_t stream = fuzz_stream_of(started->operation);
    d1_arg_changed changed;
    d1_arg_change change;
    memcpy(&changed, started->arg, sizeof changed);
    memcpy(&change, started->arg, sizeof change);
    if (stream == NO_STREAM) {
        expected.push_change = change.change;
        expected.push_rounds = change.rounds;
        expected.push_phase = started->operation == D1_OP_PUSH ? D1_SYNC_PHASE_PUSH : D1_SYNC_PHASE_CHECK;
        fuzz_set(&expected, D1_SYNC_COUNT_PUSH, 0);
        return;
    }
    if (first_page(stream, started->arg)) {
        expected.stream[stream].pages = 0;
        expected.stream[stream].skipped = 0;
        expected.stream[stream].going = stream == D1_SYNC_STREAM_RESV_CHANGED && changed.from_ms == 0
                                            ? (uint8_t)D1_SYNC_GOING_WHOLE_TABLE : (uint8_t)D1_SYNC_GOING_PAGES;
    } else if (expected.stream[stream].going == D1_SYNC_GOING_NO) {
        expected.stream[stream].going = D1_SYNC_GOING_PAGES;
    }
    memcpy(expected.stream[stream].next, started->arg, sizeof expected.stream[stream].next);
}

static bool started_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    d1_started started;
    memcpy(&started, payload, sizeof started);
    uint32_t hold = before->left_s[D1_SYNC_COUNT_HOLD];
    expected = *before;
    if (d1_sync_fuzz_known(before->operation) || before->call == started.call || !d1_sync_fuzz_known(started.operation)) {
        return same(after);
    }
    expected.call = started.call;
    expected.operation = started.operation;
    memcpy(expected.arg, started.arg, sizeof expected.arg);
    fuzz_set(&expected, D1_SYNC_COUNT_CALL, D1_SYNC_GIVE_UP_S);
    expected.left_s[D1_SYNC_COUNT_HOLD] = hold > UINT32_MAX - D1_SYNC_CALL_COST_S ? UINT32_MAX : hold + D1_SYNC_CALL_COST_S;
    start_model(&started);
    return same(after);
}

static bool ended_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    d1_ended ended;
    memcpy(&ended, payload, sizeof ended);
    expected = *before;
    if (d1_sync_fuzz_known(before->operation) && ended.call == before->call && ended.operation == before->operation) {
        fuzz_end_model(&expected, &ended);
    }
    return same(after);
}

static bool restart_holds(const d1_sync_sync *before, const d1_sync_sync *after) {
    memset(&expected, 0, sizeof expected);
    memcpy(expected.book, before->book, sizeof expected.book);
    expected.book_next = before->book_next;
    expected.call = before->call;
    if (d1_sync_fuzz_known(before->operation)) {
        memcpy(expected.arg, before->arg, sizeof expected.arg);
        expected.operation = before->operation;
        expected.left_s[D1_SYNC_COUNT_CALL] = before->left_s[D1_SYNC_COUNT_CALL];
        expected.fresh = (uint16_t)(before->fresh & CALL_BIT);
    }
    return same(after);
}

static bool wanted_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    sync_run_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    expected = *before;
    if (wanted.adapter == SYNC_ADAPTER_D1) {
        for (uint32_t stream = 0; stream < D1_SYNC_STREAMS; stream++) expected.left_s[D1_SYNC_COUNT_DUE + stream] = 0;
        expected.left_s[D1_SYNC_COUNT_RETRY] = 0;
        expected.left_s[D1_SYNC_COUNT_PUSH] = 0;
        expected.not_configured = 0;
    }
    return same(after);
}

static bool again_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    d1_pull_again again;
    memcpy(&again, payload, sizeof again);
    uint8_t stream = fuzz_stream_of(again.operation);
    d1_arg_changed window;
    memcpy(&window, again.arg, sizeof window);
    expected = *before;
    if (stream == NO_STREAM) return same(after);
    if (stream == D1_SYNC_STREAM_RESV_CHANGED && window.from_ms < before->cursor_ms) {
        expected.cursor_ms = window.from_ms > 0 ? window.from_ms : 0;
        memset(expected.cursor_id, 0, sizeof expected.cursor_id);
    }
    expected.stream[stream].going = D1_SYNC_GOING_NO;
    expected.left_s[D1_SYNC_COUNT_DUE + stream] = 0;
    return same(after);
}

static bool unsure_holds(const d1_sync_sync *before, const d1_sync_sync *after, const unsigned char *payload) {
    d1_unsure unsure;
    memcpy(&unsure, payload, sizeof unsure);
    uint32_t found = D1_SYNC_BOOK_CAP;
    expected = *before;
    for (uint32_t index = 0; index < D1_SYNC_BOOK_CAP && found == D1_SYNC_BOOK_CAP; index++) {
        if (before->book[index].open != 0 && before->book[index].change == unsure.change) found = index;
    }
    if (found == D1_SYNC_BOOK_CAP) return same(after);
    expected.book[found].open = 0;
    expected.push_change = unsure.change;
    expected.push_rounds = before->book[found].rounds < UINT8_MAX ? (uint8_t)(before->book[found].rounds + 1u) : UINT8_MAX;
    expected.push_phase = D1_SYNC_PHASE_CHECK;
    fuzz_set(&expected, D1_SYNC_COUNT_PUSH, 0);
    return same(after);
}

static bool forward_holds(const d1_sync_sync *before, const d1_sync_sync *after, const fuzz_record *record) {
    d1_arg_change arg;
    uint32_t change;
    d1_sync_sent *sent = &expected.book[before->book_next % D1_SYNC_BOOK_CAP];
    memcpy(&change, record->payload, sizeof change);
    memcpy(&arg, before->arg, sizeof arg);
    expected = *before;
    if (!fuzz_change_op(before->operation) || change != arg.change) return same(after);
    memset(sent, 0, sizeof *sent);
    sent->seq = record->seq;
    sent->change = change;
    sent->operation = before->operation;
    sent->rounds = arg.rounds;
    sent->open = 1;
    expected.book_next = (before->book_next % D1_SYNC_BOOK_CAP + 1u) % D1_SYNC_BOOK_CAP;
    return same(after);
}

bool d1_sync_fuzz_fold_holds(const d1_sync_sync *before, const d1_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record) {
    if (entry == &clock_tick_entry) return tick_holds(before, after, record->payload);
    if (entry == &clock_wake_entry) return wake_holds(before, after, record->payload);
    if (entry == &ev_rt_started_entry) return restart_holds(before, after);
    if (entry == &sync_run_wanted_entry) return wanted_holds(before, after, record->payload);
    if (entry == &d1_pull_again_entry) return again_holds(before, after, record->payload);
    if (entry == &d1_started_entry) return started_holds(before, after, record->payload);
    if (entry == &d1_ended_entry) return ended_holds(before, after, record->payload);
    if (entry == &d1_unsure_entry) return unsure_holds(before, after, record->payload);
    return forward_holds(before, after, record);
}
