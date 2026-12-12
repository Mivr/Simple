#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_sync/tests/icash_sync_fuzz.h"

enum { MODEL_LIST_CAP = ICASH_SYNC_QUEUE_CAP + ICASH_LISTED_IDS, CALL_BIT = 1 };

static icash_sync_sync expected;

bool icash_sync_fuzz_known(uint16_t operation) {
    return operation >= ICASH_OP_ITEMS && operation <= ICASH_OP_GROUP_UPDATE;
}

uint32_t icash_sync_fuzz_left_after(const icash_sync_sync *sync, uint32_t count, uint32_t step_s) {
    if (((uint32_t)sync->fresh >> count) & 1u) return sync->left_s[count];
    return sync->left_s[count] > step_s ? sync->left_s[count] - step_s : 0u;
}

static bool same(const icash_sync_sync *after) {
    return memcmp(&expected, after, sizeof expected) == 0;
}

static bool tick_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    uint32_t step = tick.missed == UINT32_MAX ? UINT32_MAX : tick.missed + 1u;
    expected = *before;
    for (uint32_t count = 0; count < ICASH_SYNC_COUNTS; count++) expected.left_s[count] = icash_sync_fuzz_left_after(before, count, step);
    expected.fresh = 0;
    expected.wake_s = 0;
    return same(after);
}

static bool wake_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    clock_wake wake;
    uint32_t asked;
    memcpy(&wake, payload, sizeof wake);
    asked = wake.after_s > 1u ? wake.after_s : 1u;
    expected = *before;
    if (before->wake_s == 0 || asked < before->wake_s) expected.wake_s = asked;
    return same(after);
}

static bool started_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    icash_started started;
    memcpy(&started, payload, sizeof started);
    bool taken = before->operation == 0 && before->call != started.call && icash_sync_fuzz_known(started.operation);
    if (!taken) {
        expected = *before;
        return same(after);
    }
    return after->operation == started.operation && after->call == started.call && after->reason_set == 0 &&
           after->left_s[ICASH_SYNC_COUNT_CALL] == ICASH_SYNC_GIVE_UP_S && (after->fresh & CALL_BIT) != 0 &&
           memcmp(&after->arg, started.arg, sizeof after->arg) == 0;
}

static bool ended_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    icash_ended ended;
    memcpy(&ended, payload, sizeof ended);
    if (!icash_sync_fuzz_known(before->operation) || ended.call != before->call) {
        expected = *before;
        return same(after);
    }
    return after->operation == 0 && after->reason_set == 0 && after->call == before->call;
}

static bool text_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    icash_refusal_text text;
    memcpy(&text, payload, sizeof text);
    expected = *before;
    if (icash_sync_fuzz_known(before->operation) && text.call == before->call) {
        memcpy(expected.reason, text.reason, sizeof expected.reason);
        expected.reason_call = text.call;
        expected.reason_set = 1;
    }
    return same(after);
}

static bool unsure_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    icash_unsure unsure;
    memcpy(&unsure, payload, sizeof unsure);
    uint32_t found = ICASH_SYNC_BOOK_CAP;
    for (uint32_t index = 0; index < ICASH_SYNC_BOOK_CAP && found == ICASH_SYNC_BOOK_CAP; index++) {
        const icash_sync_sent *sent = &before->book[index];
        if (sent->open != 0 && sent->change == unsure.change && sent->operation == unsure.operation) found = index;
    }
    if (found == ICASH_SYNC_BOOK_CAP) {
        expected = *before;
        return same(after);
    }
    return after->book[found].open == 0 && after->book[found].seq == before->book[found].seq;
}

static bool would_change(const icash_sync_sync *before) {
    if (before->pull_wanted == 0 || before->pass_wanted == 0 || before->deleted_wanted == 0 || before->open_wanted == 0) {
        return true;
    }
    return (before->retry_set != 0 && before->last_outcome != OUTCALL_OUTCOME_LIMITED) || before->config_set != 0;
}

static bool wanted_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    sync_run_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    expected = *before;
    if (wanted.adapter == SYNC_ADAPTER_ICASH && would_change(before)) {
        expected.pull_wanted = expected.pass_wanted = expected.deleted_wanted = expected.open_wanted = 1;
        expected.config_set = 0;
        expected.left_s[ICASH_SYNC_COUNT_CONFIG] = 0;
        if (before->last_outcome != OUTCALL_OUTCOME_LIMITED) {
            expected.retry_set = 0;
            expected.left_s[ICASH_SYNC_COUNT_RETRY] = 0;
            expected.fail_streak = 0;
        }
    }
    return same(after);
}

static bool restart_holds(const icash_sync_sync *before, const icash_sync_sync *after) {
    memset(&expected, 0, sizeof expected);
    memcpy(expected.book, before->book, sizeof expected.book);
    expected.book_next = before->book_next;
    if (icash_sync_fuzz_known(before->operation)) {
        expected.arg = before->arg;
        expected.call = before->call;
        expected.operation = before->operation;
        expected.left_s[ICASH_SYNC_COUNT_CALL] = before->left_s[ICASH_SYNC_COUNT_CALL];
        expected.fresh = (uint16_t)(before->fresh & CALL_BIT);
    }
    return same(after);
}

static bool change_class(const ev_entry *entry) {
    return entry == &pos_change_done_entry || entry == &pos_change_refused_entry;
}

static bool forward_holds(const icash_sync_sync *before, const icash_sync_sync *after, const ev_entry *entry,
                          const fuzz_record *record) {
    uint32_t change;
    bool change_op = before->operation == ICASH_OP_ADD || before->operation == ICASH_OP_UPDATE;
    bool group_op = before->operation == ICASH_OP_GROUP_ADD || before->operation == ICASH_OP_GROUP_UPDATE;
    memcpy(&change, record->payload, sizeof change);
    expected = *before;
    if (change == before->arg.item_id && ((change_class(entry) && change_op) || (!change_class(entry) && group_op))) {
        icash_sync_sent *sent = &expected.book[before->book_next % ICASH_SYNC_BOOK_CAP];
        memset(sent, 0, sizeof *sent);
        sent->seq = record->seq;
        sent->change = change;
        sent->operation = before->operation;
        sent->open = 1;
        expected.book_next = (before->book_next % ICASH_SYNC_BOOK_CAP + 1u) % ICASH_SYNC_BOOK_CAP;
    }
    return same(after);
}

static uint32_t ring_list(const icash_sync_sync *sync, uint32_t *list) {
    uint32_t length = sync->queue_len < ICASH_SYNC_QUEUE_CAP ? sync->queue_len : ICASH_SYNC_QUEUE_CAP;
    for (uint32_t index = 0; index < length; index++) {
        list[index] = sync->queue[((uint32_t)sync->queue_head + index) % ICASH_SYNC_QUEUE_CAP];
    }
    return length;
}

static bool listed_in(const uint32_t *list, uint32_t length, uint32_t receipt) {
    for (uint32_t index = 0; index < length; index++) {
        if (list[index] == receipt) return true;
    }
    return false;
}

bool fuzz_queue_holds(const icash_sync_sync *before, const icash_sync_sync *after, const uint32_t *ids, uint32_t count) {
    static uint32_t model[MODEL_LIST_CAP];
    static uint32_t seen[MODEL_LIST_CAP];
    uint32_t length = ring_list(before, model);
    if (before->queue_len > ICASH_SYNC_QUEUE_CAP) return after->queue_len == before->queue_len;
    for (uint32_t index = 0; index < count && index < ICASH_LISTED_IDS; index++) {
        if (ids[index] == 0 || listed_in(model, length, ids[index]) || length >= ICASH_SYNC_QUEUE_CAP) continue;
        model[length++] = ids[index];
    }
    return ring_list(after, seen) == length && memcmp(seen, model, length * sizeof model[0]) == 0;
}

static bool queued_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    icash_queued queued;
    memcpy(&queued, payload, sizeof queued);
    return fuzz_queue_holds(before, after, queued.ids, queued.count) && after->call == before->call &&
           (before->pass_overflow == 0 || after->pass_overflow == 1);
}

static bool again_holds(const icash_sync_sync *before, const icash_sync_sync *after, const unsigned char *payload) {
    icash_pull_again again;
    memcpy(&again, payload, sizeof again);
    icash_arg arg;
    memcpy(&arg, again.arg, sizeof arg);
    if (again.operation == ICASH_OP_RECEIPT) return fuzz_queue_holds(before, after, &arg.item_id, 1);
    if (again.operation == ICASH_OP_ITEMS || again.operation == ICASH_OP_GROUPS) return after->pull_wanted == 1;
    if (again.operation == ICASH_OP_COMPLETED) return after->pass_wanted == 1;
    if (again.operation == ICASH_OP_DELETED) return after->deleted_wanted == 1;
    if (again.operation == ICASH_OP_OPEN) return after->open_wanted == 1;
    expected = *before;
    return same(after);
}

static bool calls_hold(const icash_sync_sync *before, const icash_sync_sync *after, const ev_entry *entry,
                       const fuzz_record *record) {
    if (entry == &icash_started_entry) return started_holds(before, after, record->payload);
    if (entry == &icash_ended_entry) return ended_holds(before, after, record->payload);
    if (entry == &icash_unsure_entry) return unsure_holds(before, after, record->payload);
    if (entry == &icash_refusal_text_entry) {
        return text_holds(before, after, record->payload);
    }
    return forward_holds(before, after, entry, record);
}

bool icash_sync_fuzz_fold_holds(const icash_sync_sync *before, const icash_sync_sync *after, const ev_entry *entry,
                     const fuzz_record *record) {
    if (entry == &clock_tick_entry) return tick_holds(before, after, record->payload);
    if (entry == &clock_wake_entry) return wake_holds(before, after, record->payload);
    if (entry == &ev_rt_started_entry) return restart_holds(before, after);
    if (entry == &sync_run_wanted_entry) return wanted_holds(before, after, record->payload);
    if (entry == &icash_queued_entry) return queued_holds(before, after, record->payload);
    if (entry == &icash_pull_again_entry) return again_holds(before, after, record->payload);
    return calls_hold(before, after, entry, record);
}
