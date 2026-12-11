#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_part.h"

static void succeed(outside_status_verdict *verdict, uint32_t skipped) {
    verdict->succeeded = true;
    verdict->skipped = skipped;
}

static void fail(outside_status_verdict *verdict, uint8_t outcome) {
    verdict->failed = true;
    verdict->outcome = outcome;
}

static bool quiet_icash_answer(uint8_t answer) {
    return answer == ICASH_ANSWER_LOGGED_IN || answer == ICASH_ANSWER_SESSION_LOST || answer == ICASH_ANSWER_SORT_REFUSED;
}

void outside_status_judge_icash(const icash_ended *ended, outside_status_verdict *verdict) {
    icash_done done;
    memcpy(&done, ended->done, sizeof done);
    memset(verdict, 0, sizeof *verdict);
    if (ended->note == ICASH_NOTE_NOT_CONFIGURED) {
        fail(verdict, OUTCALL_OUTCOME_NOT_CONFIGURED);
    } else if (ended->note == ICASH_NOTE_STALE || quiet_icash_answer(done.answer)) {
        return;
    } else if (done.answer == ICASH_ANSWER_CHANGE_REFUSED) {
        fail(verdict, OUTCALL_OUTCOME_REFUSED);
    } else if (ended->outcome == OUTCALL_OUTCOME_OK) {
        succeed(verdict, done.skipped);
    } else {
        fail(verdict, ended->outcome);
    }
}

void outside_status_judge_viva(const viva_ended *ended, outside_status_verdict *verdict) {
    viva_done done;
    memcpy(&done, ended->done, sizeof done);
    memset(verdict, 0, sizeof *verdict);
    if (ended->note == VIVA_NOTE_NOT_CONFIGURED) {
        fail(verdict, OUTCALL_OUTCOME_NOT_CONFIGURED);
    } else if (ended->note == VIVA_NOTE_ACCOUNT_OFF || done.answer == VIVA_ANSWER_TOKEN || viva_ended_token_missing(ended)) {
        return;
    } else if (ended->outcome == OUTCALL_OUTCOME_OK) {
        succeed(verdict, done.skipped);
    } else {
        fail(verdict, ended->outcome);
    }
}

void outside_status_judge_fetch(const signin_fetch_status *event, outside_status_verdict *verdict) {
    memset(verdict, 0, sizeof *verdict);
    if (event->outcome == OUTCALL_OUTCOME_OK) {
        succeed(verdict, 0);
    } else {
        fail(verdict, event->outcome);
    }
}
