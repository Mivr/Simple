#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/src/outcall_rules.h"

uint32_t outcall_count(const outcall_calls *calls) {
    return calls->count < OUTCALL_QUEUE_SLOTS ? calls->count : OUTCALL_QUEUE_SLOTS;
}

bool outcall_service_known(uint16_t service) {
    return service >= 1u && service <= OUTCALL_QUEUE_SERVICES;
}

bool outcall_want_fits(const outcall_calls *calls, const outcall_want *want) {
    return outcall_service_known(want->service) && calls->count < OUTCALL_QUEUE_SLOTS;
}

bool outcall_find_flying(const outcall_calls *calls, uint64_t go_seq, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (slot->phase == OUTCALL_PHASE_FLYING && slot->go_seq == go_seq) {
            *index = place;
            return true;
        }
    }
    return false;
}

bool outcall_oldest_queued(const outcall_calls *calls, uint16_t service, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (slot->phase == OUTCALL_PHASE_QUEUED && slot->want.service == service) {
            *index = place;
            return true;
        }
    }
    return false;
}

bool outcall_queued_for_go(const outcall_calls *calls, const outcall_go *sent, uint32_t *index) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        bool same = slot->want.service == sent->service && slot->want.call == sent->call;
        if (slot->phase == OUTCALL_PHASE_QUEUED && same) {
            *index = place;
            return true;
        }
    }
    return false;
}

bool outcall_service_flying(const outcall_calls *calls, uint16_t service) {
    uint32_t count = outcall_count(calls);
    for (uint32_t place = 0; place < count; place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (slot->phase == OUTCALL_PHASE_FLYING && slot->want.service == service) return true;
    }
    return false;
}

bool outcall_service_paced(const outcall_service *pace, int64_t now_us) {
    if (pace->backoff_pending_s > 0u) return true;
    return pace->backing != 0u && now_us < pace->backoff_until_us;
}

bool outcall_slot_lost(const outcall_slot *slot, int64_t now_us) {
    return slot->phase == OUTCALL_PHASE_FLYING && now_us >= slot->lost_at_us;
}

static uint8_t attempts_allowed(uint8_t asked) {
    if (asked == 0u) return 1u;
    return asked > OUTCALL_ATTEMPTS_MAX ? (uint8_t)OUTCALL_ATTEMPTS_MAX : asked;
}

static uint8_t attempts_shown(uint8_t attempts) {
    return attempts > OUTCALL_ATTEMPTS_MAX ? (uint8_t)OUTCALL_ATTEMPTS_MAX : attempts;
}

static uint8_t known_outcome(uint8_t outcome) {
    return outcome > OUTCALL_OUTCOME_MAX ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : outcome;
}

bool outcall_repeats(const outcall_slot *slot, const outcall_result *result) {
    bool failed = result->outcome >= OUTCALL_OUTCOME_REFUSED && result->outcome <= OUTCALL_OUTCOME_NOT_CONFIGURED;
    return result->exchanged == 0u && failed && slot->attempts < attempts_allowed(slot->want.attempts_max);
}

uint32_t outcall_retry_capped(uint32_t seconds) {
    return seconds > OUTCALL_RETRY_AFTER_MAX ? (uint32_t)OUTCALL_RETRY_AFTER_MAX : seconds;
}

int64_t outcall_later(int64_t base_us, int64_t span_us) {
    if (span_us <= 0) return base_us;
    return base_us > INT64_MAX - span_us ? INT64_MAX : base_us + span_us;
}

bool outcall_go_time_fits(int64_t now_us) {
    int64_t span = (int64_t)OUTCALL_QUEUE_START_BY_US + (int64_t)OUTCALL_BUDGET_MAX_MS * OUTCALL_QUEUE_US_PER_MS;
    return now_us != INT64_MIN && now_us <= INT64_MAX - span;
}

int64_t outcall_lost_at(const outcall_go *sent, const ev_head *head) {
    int64_t by_deadline = outcall_later(sent->deadline_us, OUTCALL_QUEUE_LOST_AFTER_US);
    int64_t by_go;
    if (!ev_time_known(head)) return by_deadline;
    by_go = outcall_later(head->time_us, OUTCALL_QUEUE_WAIT_MAX_US);
    return by_go < by_deadline ? by_go : by_deadline;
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
    done.retry_after_s = outcall_retry_capped(result->retry_after_s);
    done.commands = result->commands;
    done.http_status = result->http_status <= OUTCALL_STATUS_MAX ? result->http_status : 0u;
    memcpy(done.done_arg, result->done_arg, sizeof done.done_arg);
    return done;
}

static uint32_t budget_ms(uint32_t asked) {
    if (asked == 0u) return OUTCALL_QUEUE_BUDGET_DEFAULT_MS;
    return asked > OUTCALL_BUDGET_MAX_MS ? (uint32_t)OUTCALL_BUDGET_MAX_MS : asked;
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
    sent.start_by_us = now_us + OUTCALL_QUEUE_START_BY_US;
    sent.deadline_us = sent.start_by_us + (int64_t)sent.budget_ms * OUTCALL_QUEUE_US_PER_MS;
    memcpy(sent.arg, slot->want.arg, sizeof sent.arg);
    return sent;
}
