#include <string.h>

#include "systems/club/bank/banktool/src/banktool_internal.h"

typedef struct {
    const char *not_done;
    uint16_t command;
    uint16_t answer;
} close_kind_t;

static const char *const mark_names[] = {"request_id", "paid_date"};
static const char *const cancel_names[] = {"request_id"};
static const close_kind_t mark_kind = {"Not marked: the change could not be recorded.", PAYREQ_MARK_PAID,
                                       PAYREQ_PAYMENT_MARKED};
static const close_kind_t cancel_kind = {"Not cancelled: the change could not be recorded.", PAYREQ_CANCEL,
                                         PAYREQ_CANCEL_RECORDED};

static bool refuse_closed(core_buf_t *text, const payreq_record_t *record) {
    banktool_put(text, "Refused: request ");
    banktool_put_u64(text, record->request);
    banktool_put(text, " is already ");
    if (record->status == PAYREQ_PAID) {
        banktool_put(text, "paid on ");
        banktool_put_date(text, record->paid_day);
    } else {
        banktool_put(text, "cancelled");
    }
    return banktool_fail(text, "; nothing changed.");
}

static bool close_failed(core_buf_t *text, const banktool_run_t *run, uint32_t request, banktool_result_t result,
                         const close_kind_t *kind) {
    const payreq_record_t *record = payreq_get(run->payreq, request);
    if (result.outcome == BANKTOOL_REFUSED && result.reason == PAYREQ_REJECT_NOT_REQUESTED && record != NULL &&
        record->status != PAYREQ_REQUESTED) {
        return refuse_closed(text, record);
    }
    if (result.outcome != BANKTOOL_REFUSED) return banktool_fail(text, kind->not_done);
    banktool_put(text, "Refused: the change is not valid (reason ");
    banktool_put_u64(text, result.reason);
    return banktool_fail(text, "); nothing changed.");
}

static bool submit_close(banktool_run_t *run, uint32_t request, const void *payload, size_t bytes,
                         const close_kind_t *kind, core_buf_t *text) {
    const payreq_record_t *record = payreq_get(run->payreq, request);
    banktool_result_t result;
    if (record->status != PAYREQ_REQUESTED) return refuse_closed(text, record);
    result = banktool_submit(run->ctx, kind->command, payload, bytes, kind->answer);
    if (result.outcome == BANKTOOL_ANSWERED) return true;
    return close_failed(text, run, request, result, kind);
}

static bool paid_day_arg(const banktool_run_t *run, const json_value_t *args, int32_t *day, core_buf_t *text) {
    banktool_arg_t got = banktool_arg_date(args, "paid_date", day, text);
    if (got == BANKTOOL_ARG_BAD) return false;
    if (got == BANKTOOL_ARG_ABSENT) *day = run->today;
    return banktool_paid_window(*day, run->today, text);
}

static bool mark_args(const banktool_run_t *run, const json_value_t *args, payreq_paid_t *paid, core_buf_t *text) {
    memset(paid, 0, sizeof *paid);
    if (!banktool_args_object(args, text)) return false;
    if (!banktool_args_known(args, mark_names, sizeof mark_names / sizeof mark_names[0], text)) return false;
    if (!banktool_arg_request(run, args, true, &paid->request, text)) return false;
    return paid_day_arg(run, args, &paid->paid_day, text);
}

bool banktool_mark_paid(banktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    payreq_paid_t paid;
    if (!mark_args(run, args, &paid, text)) return false;
    paid.marked_by = run->ctx->env.call->person;
    paid.marked_utc = run->now_utc;
    paid.paid_by = PAYREQ_PAID_BY_PERSON;
    if (!submit_close(run, paid.request, &paid, sizeof paid, &mark_kind, text)) return false;
    banktool_put(text, "Marked request ");
    banktool_put_u64(text, paid.request);
    banktool_put(text, " paid on ");
    banktool_put_date(text, paid.paid_day);
    banktool_put_line(text, ".");
    banktool_put_request_line(text, run, payreq_get(run->payreq, paid.request));
    return true;
}

static bool cancel_args(const banktool_run_t *run, const json_value_t *args, payreq_cancel_t *cancel,
                        core_buf_t *text) {
    memset(cancel, 0, sizeof *cancel);
    if (!banktool_args_object(args, text)) return false;
    if (!banktool_args_known(args, cancel_names, sizeof cancel_names / sizeof cancel_names[0], text)) return false;
    return banktool_arg_request(run, args, true, &cancel->request, text);
}

bool banktool_cancel_request(banktool_run_t *run, const json_value_t *args, core_buf_t *text) {
    payreq_cancel_t cancel;
    if (!cancel_args(run, args, &cancel, text)) return false;
    cancel.cancelled_by = run->ctx->env.call->person;
    cancel.cancelled_utc = run->now_utc;
    if (!submit_close(run, cancel.request, &cancel, sizeof cancel, &cancel_kind, text)) return false;
    banktool_put(text, "Cancelled request ");
    banktool_put_u64(text, cancel.request);
    banktool_put_line(text, ".");
    banktool_put_request_line(text, run, payreq_get(run->payreq, cancel.request));
    return true;
}
