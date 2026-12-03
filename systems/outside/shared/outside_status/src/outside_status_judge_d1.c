#include <string.h>

#include "systems/outside/shared/outside_status/src/outside_status_part.h"

static bool is_read(uint16_t operation) {
    return operation >= D1_OP_RESV_CHANGED && operation <= D1_OP_SERIES;
}

static bool has_skipped(uint16_t operation) {
    return operation != D1_OP_RESV_MISSING && is_read(operation);
}

static bool change_verdict_holds(uint16_t operation, uint8_t verdict) {
    bool settled = verdict == D1_DONE_APPLIED || verdict == D1_DONE_FAILED;
    if (operation == D1_OP_CHECK) return settled || verdict == D1_DONE_NOT_APPLIED;
    return operation == D1_OP_PUSH && (settled || verdict == D1_DONE_UNSURE);
}

static bool answer_holds(const d1_ended *ended) {
    uint8_t first = ended->done[0];
    if (is_read(ended->operation)) return first == D1_DONE_ROWS;
    return change_verdict_holds(ended->operation, first);
}

static void judge_answer(const d1_ended *ended, outside_status_verdict *verdict) {
    d1_done_page page;
    memcpy(&page, ended->done, sizeof page);
    if (is_read(ended->operation)) verdict->succeeded = true;
    if (answer_holds(ended)) {
        verdict->skipped = has_skipped(ended->operation) ? page.skipped : 0u;
        return;
    }
    verdict->failed = true;
    verdict->outcome = OUTCALL_OUTCOME_BAD_ANSWER;
}

static void judge_trouble(const d1_ended *ended, outside_status_verdict *verdict) {
    bool unbuilt = ended->outcome == OUTCALL_OUTCOME_REFUSED && ended->http_status == 0;
    if (unbuilt && !is_read(ended->operation)) return;
    verdict->failed = true;
    verdict->outcome = unbuilt || ended->outcome == OUTCALL_OUTCOME_NOT_CONFIGURED ? OUTCALL_OUTCOME_NOT_CONFIGURED
                                                                                  : ended->outcome;
}

void outside_status_judge_d1(const d1_ended *ended, outside_status_verdict *verdict) {
    memset(verdict, 0, sizeof *verdict);
    if (ended->outcome == OUTCALL_OUTCOME_OK) {
        judge_answer(ended, verdict);
    } else {
        judge_trouble(ended, verdict);
    }
}
