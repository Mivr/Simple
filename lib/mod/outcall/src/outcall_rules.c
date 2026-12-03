#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/src/outcall_rules.h"

_Static_assert(OUTCALL_QUEUE_HOLD_MAX_S == OUTCALL_RETRY_AFTER_MAX, "a hold is capped as the done's retry_after_s");

uint32_t outcall_count(const outcall_calls *calls) {
    return calls->count < OUTCALL_QUEUE_SLOTS ? calls->count : OUTCALL_QUEUE_SLOTS;
}

bool outcall_service_known(uint16_t service) {
    return service >= 1u && service <= OUTCALL_QUEUE_SERVICES;
}

bool outcall_want_fits(const outcall_calls *calls, const outcall_want *want) {
    return outcall_service_known(want->service) && calls->count < OUTCALL_QUEUE_SLOTS;
}

static bool awaited(const outcall_slot *slot) {
    return slot->phase == OUTCALL_PHASE_FLYING && slot->repeat == 0u;
}

static bool waiting_to_go(const outcall_slot *slot) {
    return slot->phase == OUTCALL_PHASE_QUEUED || (slot->phase == OUTCALL_PHASE_FLYING && slot->repeat != 0u);
}

bool outcall_find_flying(const outcall_calls *calls, uint64_t go_seq, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        if (awaited(&calls->slots[place]) && calls->slots[place].go_seq == go_seq) {
            *index = place;
            return true;
        }
    }
    return false;
}

bool outcall_next_to_go(const outcall_calls *calls, uint16_t service, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        if (waiting_to_go(&calls->slots[place]) && calls->slots[place].want.service == service) {
            *index = place;
            return true;
        }
    }
    return false;
}

bool outcall_slot_for_go(const outcall_calls *calls, const outcall_go *sent, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        bool same = slot->want.service == sent->service && slot->want.call == sent->call;
        if (waiting_to_go(slot) && same) {
            *index = place;
            return true;
        }
    }
    return false;
}

static uint8_t attempts_shown(uint8_t attempts) {
    return attempts > OUTCALL_ATTEMPTS_MAX ? (uint8_t)OUTCALL_ATTEMPTS_MAX : attempts;
}

static bool done_closes(const outcall_slot *slot, const outcall_done *done) {
    bool same = slot->want.call == done->call && slot->want.service == done->service;
    if (slot->phase != OUTCALL_PHASE_FLYING || done->attempts == 0u) return false;
    return same && slot->want.operation == done->operation && attempts_shown(slot->attempts) == done->attempts;
}

bool outcall_slot_for_done(const outcall_calls *calls, const outcall_done *done, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        if (done_closes(&calls->slots[place], done)) {
            *index = place;
            return true;
        }
    }
    return false;
}

bool outcall_service_flying(const outcall_calls *calls, uint16_t service) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        if (awaited(&calls->slots[place]) && calls->slots[place].want.service == service) return true;
    }
    return false;
}

uint32_t outcall_left_after(uint32_t left_s, uint8_t fresh, uint32_t missed) {
    uint64_t passed = (uint64_t)missed + 1u;
    if (fresh != 0u) return left_s;
    return passed >= left_s ? 0u : (uint32_t)(left_s - passed);
}

bool outcall_slot_lost(const outcall_slot *slot, uint32_t missed) {
    return awaited(slot) && outcall_left_after(slot->lost_left_s, slot->fresh, missed) == 0u;
}

bool outcall_slot_held(const outcall_slot *slot, uint32_t missed) {
    return slot->repeat != 0u && outcall_left_after(slot->hold_s, slot->fresh, missed) > 0u;
}

bool outcall_service_held(const outcall_service *hold, uint32_t missed) {
    return outcall_left_after(hold->hold_left_s, hold->fresh, missed) > 0u;
}

static uint8_t attempts_allowed(uint8_t asked) {
    if (asked == 0u) return 1u;
    return asked > OUTCALL_ATTEMPTS_MAX ? (uint8_t)OUTCALL_ATTEMPTS_MAX : asked;
}

static uint8_t known_outcome(uint8_t outcome) {
    return outcome > OUTCALL_OUTCOME_MAX ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : outcome;
}

bool outcall_repeats(const outcall_slot *slot, const outcall_result *result) {
    bool failed = result->outcome >= OUTCALL_OUTCOME_REFUSED && result->outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED;
    return result->exchanged == 0u && failed && slot->attempts < attempts_allowed(slot->want.attempts_max);
}

uint32_t outcall_hold_capped(uint32_t seconds) {
    return seconds > OUTCALL_QUEUE_HOLD_MAX_S ? (uint32_t)OUTCALL_QUEUE_HOLD_MAX_S : seconds;
}

static uint32_t budget_ms(uint32_t asked) {
    if (asked == 0u) return OUTCALL_QUEUE_BUDGET_DEFAULT_MS;
    return asked > OUTCALL_BUDGET_MAX_MS ? (uint32_t)OUTCALL_BUDGET_MAX_MS : asked;
}

uint32_t outcall_lost_left(uint32_t budget) {
    uint32_t budget_s = (budget_ms(budget) + OUTCALL_QUEUE_US_PER_MS - 1u) / OUTCALL_QUEUE_US_PER_MS;
    uint32_t left = OUTCALL_QUEUE_START_BY_S + budget_s + OUTCALL_QUEUE_LOST_AFTER_S;
    return left < OUTCALL_QUEUE_WAIT_MAX_S ? left : (uint32_t)OUTCALL_QUEUE_WAIT_MAX_S;
}

outcall_done outcall_done_unanswered(const outcall_slot *slot, uint8_t outcome) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = slot->want.call;
    done.service = slot->want.service;
    done.operation = slot->want.operation;
    done.outcome = outcome;
    done.attempts = attempts_shown(slot->attempts);
    return done;
}

outcall_done outcall_done_refused(const outcall_want *want) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = want->call;
    done.service = want->service;
    done.operation = want->operation;
    done.outcome = OUTCALL_OUTCOME_LIMITED;
    return done;
}

outcall_done outcall_done_answered(const outcall_slot *slot, const outcall_result *result) {
    outcall_done done = outcall_done_unanswered(slot, known_outcome(result->outcome));
    done.retry_after_s = outcall_hold_capped(result->retry_after_s);
    done.commands = result->commands;
    done.http_status = result->http_status <= OUTCALL_STATUS_MAX ? result->http_status : 0u;
    memcpy(done.done_arg, result->done_arg, sizeof done.done_arg);
    return done;
}

static int64_t later(int64_t base_us, int64_t span_us) {
    return base_us > INT64_MAX - span_us ? INT64_MAX : base_us + span_us;
}

outcall_go outcall_go_of(const outcall_calls *calls, const outcall_slot *slot, int64_t now_us) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    sent.starts = calls->starts;
    sent.call = slot->want.call;
    sent.service = slot->want.service;
    sent.operation = slot->want.operation;
    sent.budget_ms = budget_ms(slot->want.budget_ms);
    sent.attempt = slot->attempts < OUTCALL_ATTEMPTS_MAX ? (uint8_t)(slot->attempts + 1u) : (uint8_t)OUTCALL_ATTEMPTS_MAX;
    sent.start_by_us = later(now_us, (int64_t)OUTCALL_QUEUE_START_BY_S * OUTCALL_QUEUE_US_PER_S);
    sent.deadline_us = later(sent.start_by_us, (int64_t)sent.budget_ms * OUTCALL_QUEUE_US_PER_MS);
    memcpy(sent.arg, slot->want.arg, sizeof sent.arg);
    return sent;
}
