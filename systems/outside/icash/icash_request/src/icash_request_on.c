#include <string.h>

#include "systems/outside/icash/icash_request/src/icash_request_glue.h"

static icash_request_work *work_of(ev_out *out) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(out, &bytes);
    if (scratch == NULL || bytes < sizeof(icash_request_work)) return NULL;
    return (icash_request_work *)(void *)scratch;
}

static outcall_result result_of(const ev_head *head, uint8_t outcome) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = head->seq;
    result.outcome = outcome;
    return result;
}

static void refuse(ev_out *out, const ev_head *head) {
    outcall_result result = result_of(head, OUTCALL_OUTCOME_REFUSED);
    (void)icash_request_emit_result(out, &result);
}

static void report(const icash_request_session *part, ev_out *out, const ev_head *head) {
    uint8_t outcome = part->failure_outcome;
    outcall_result result;
    if (outcome == OUTCALL_OUTCOME_OK || outcome > OUTCALL_OUTCOME_MAX) outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    result = result_of(head, outcome);
    result.http_status = part->failure_status <= OUTCALL_STATUS_MAX ? part->failure_status : 0u;
    memcpy(result.done_arg, part->failure_done, sizeof result.done_arg);
    (void)icash_request_emit_result(out, &result);
}

static outcall_want login_want(const icash_request_session *part, const outcall_go *event) {
    outcall_want want;
    icash_arg arg;
    memset(&want, 0, sizeof want);
    memset(&arg, 0, sizeof arg);
    arg.now_utc = icash_request_arg_of(event).now_utc;
    want.call = icash_request_next_call(part->login_call);
    want.service = ICASH_REQUEST_SERVICE;
    want.operation = ICASH_OP_LOGIN;
    want.budget_ms = ICASH_REQUEST_LOGIN_BUDGET_MS;
    want.attempts_max = ICASH_REQUEST_LOGIN_ATTEMPTS;
    memcpy(want.arg, &arg, sizeof want.arg);
    return want;
}

static void ask(const icash_request_session *part, ev_out *out, const ev_head *head, const outcall_go *event) {
    outcall_result result = result_of(head, OUTCALL_OUTCOME_REFUSED);
    outcall_want want = login_want(part, event);
    icash_done done;
    memset(&done, 0, sizeof done);
    done.answer = ICASH_ANSWER_SESSION_LOST;
    done.flags = ICASH_DONE_LOGIN_ASKED;
    memcpy(result.done_arg, &done, sizeof result.done_arg);
    if (!icash_request_emit_want(out, &want)) return;
    (void)icash_request_emit_result(out, &result);
}

static void retry(const icash_request_session *part, ev_out *out, const ev_head *head, const outcall_go *event) {
    outcall_want want = login_want(part, event);
    if (!icash_request_emit_want(out, &want)) return;
    report(part, out, head);
}

static bool built(icash_request_work *work, const icash_request_session *part, const outside_money_money *money,
                  const outcall_go *event) {
    if (work == NULL || part == NULL || money == NULL) return false;
    memset(work, 0, sizeof *work);
    work->operation = event->operation;
    work->arg = icash_request_arg_of(event);
    if (!icash_request_next_nonce(part->last_nonce, work->arg.now_utc, &work->nonce)) return false;
    return icash_request_fields_write(work, money) && icash_request_templates(work);
}

static void send(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const icash_request_session *part = icash_request_read_session(view);
    icash_request_work *work = work_of(out);
    outcall_request fixed;
    unsigned char *tail;
    if (!built(work, part, icash_request_read_money(view), event)) {
        refuse(out, head);
        return;
    }
    icash_request_fixed_of(work, head, event, &fixed);
    tail = icash_request_emit_request(out, &fixed, icash_request_tail_bytes(work));
    if (tail == NULL) return;
    icash_request_tail_of(work, tail);
    ev_commit(out);
}

void icash_request_on_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out) {
    const icash_request_session *part = icash_request_read_session(view);
    icash_request_plan plan = part != NULL ? icash_request_plan_of(part, event) : ICASH_REQUEST_PLAN_REFUSE;
    if (plan == ICASH_REQUEST_PLAN_REFUSE) refuse(out, head);
    if (plan == ICASH_REQUEST_PLAN_REPORT) report(part, out, head);
    if (plan == ICASH_REQUEST_PLAN_ASK) ask(part, out, head, event);
    if (plan == ICASH_REQUEST_PLAN_RETRY) retry(part, out, head, event);
    if (plan == ICASH_REQUEST_PLAN_LOGIN || plan == ICASH_REQUEST_PLAN_CALL) send(view, head, event, out);
}
