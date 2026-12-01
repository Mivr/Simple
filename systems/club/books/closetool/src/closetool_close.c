#include <string.h>

#include "systems/club/books/closetool/src/closetool_internal.h"

static const char *const close_args[] = {"month"};
static const char *const reopen_args[] = {"month", "reason"};

static bool all_before_books(const monthcheck_t *check) {
    uint8_t index;
    for (index = 0; index < MONTHEND_ITEMS; index++) {
        if (check->items[index].state != MONTHCHECK_BEFORE_BOOKS) return false;
    }
    return true;
}

static bool settled(uint8_t state) {
    return state == MONTHCHECK_DONE || state == MONTHCHECK_WAIVED;
}

static bool refuse_month(core_buf_t *text, int32_t month, const char *words) {
    size_t start = 0;
    closetool_refuse_start(text, &start);
    closetool_put_month(text, month);
    closetool_put(text, words);
    return closetool_refuse_end(text, start);
}

static bool refuse_not_ready(core_buf_t *text, const monthcheck_t *check, int32_t month) {
    const char *separator = ": ";
    uint8_t index;
    closetool_put(text, "Refused: ");
    closetool_put_month(text, month);
    closetool_put(text, " is not ready");
    for (index = 0; index + 1u < MONTHEND_ITEMS; index++) {
        if (settled(check->items[index].state)) continue;
        closetool_put(text, separator);
        closetool_put_str(text, monthend_item_name((uint8_t)(index + 1u)));
        separator = ", ";
    }
    return closetool_fail(text, ". Nothing changed.");
}

static bool close_allowed(closetool_run_t *run, int32_t month, core_buf_t *text) {
    const monthcheck_t *check = &run->ctx->check;
    uint8_t index;
    if (!closetool_check(run, month)) return closetool_fail(text, "Refused: the checklist could not be computed.");
    if (check->closed) return refuse_month(text, month, " is already closed");
    if (all_before_books(check)) return refuse_month(text, month, " is before the books");
    for (index = 0; index + 1u < MONTHEND_ITEMS; index++) {
        if (!settled(check->items[index].state)) return refuse_not_ready(text, check, month);
    }
    if (run->today < check->close_from_day) {
        size_t start = 0;
        closetool_refuse_start(text, &start);
        closetool_put_month(text, month);
        closetool_put(text, " can be closed from ");
        closetool_put_date(text, check->close_from_day);
        return closetool_refuse_end(text, start);
    }
    return true;
}

static void put_figures(core_buf_t *text, const monthend_figures_t *figures) {
    closetool_put(text, "Figures stored: bank net ");
    closetool_put_eur(text, figures->bank_net_cents);
    closetool_put(text, "; cash net ");
    closetool_put_eur(text, figures->cash_net_cents);
    closetool_put(text, "; invoices ");
    closetool_put_eur(text, figures->invoices_euro_cents);
    closetool_put(text, "; receipts ");
    closetool_put_eur(text, figures->receipts_cents);
    closetool_put(text, "; fiscal ");
    closetool_put_eur(text, figures->fiscal_cents);
    closetool_put(text, "; undocumented ");
    closetool_put_eur(text, figures->undocumented_cents);
    closetool_put(text, "; shift pay ");
    closetool_put_eur(text, figures->shift_pay_cents);
    closetool_put_line(text, ".");
}

static bool answer_close(closetool_run_t *run, int32_t month, closetool_result_t result, core_buf_t *text) {
    closetool_refusal_t refusal = {CLOSETOOL_OBJECT_CLOSE, result.reason, 0, 0, 0, 0, month};
    if (result.outcome == CLOSETOOL_REFUSED) return closetool_refuse(text, run, &refusal);
    if (result.outcome != CLOSETOOL_ANSWERED) return closetool_not_done(text, "closed");
    closetool_put(text, "Closed ");
    closetool_put_month(text, month);
    closetool_put_line(text, ".");
    put_figures(text, &run->ctx->figures);
    closetool_put_line(text, "Build the package with the pack program, send it, then confirm package_sent.");
    return true;
}

bool closetool_close(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    monthend_close_t command;
    int32_t month = 0;
    if (!closetool_args_known(args, close_args, sizeof close_args / sizeof close_args[0], text)) return false;
    if (!closetool_month_needed(run, args, true, &month, text)) return false;
    if (!close_allowed(run, month, text)) return false;
    if (!monthcheck_figures(&run->ctx->inputs, month, &run->ctx->figures)) {
        return closetool_fail(text, "Refused: the figures could not be computed; nothing changed.");
    }
    memset(&command, 0, sizeof command);
    command.month_day = month;
    command.person = run->caller;
    command.decided_utc = run->now_utc;
    command.figures = run->ctx->figures;
    return answer_close(run, month,
                        closetool_submit(run->ctx, MONTHEND_CLOSE, &command, sizeof command, MONTHEND_CLOSED), text);
}

static bool answer_reopen(closetool_run_t *run, int32_t month, core_str_t reason, closetool_result_t result,
                          core_buf_t *text) {
    closetool_refusal_t refusal = {CLOSETOOL_OBJECT_REOPEN, result.reason, 0, 0, 0, 0, month};
    const monthend_month_t *row;
    if (result.outcome == CLOSETOOL_REFUSED) return closetool_refuse(text, run, &refusal);
    if (result.outcome != CLOSETOOL_ANSWERED) return closetool_not_done(text, "reopened");
    row = monthend_month(run->months, month);
    closetool_put(text, "Reopened ");
    closetool_put_month(text, month);
    closetool_put(text, " (reopen ");
    core_buf_put_u64(text, row == NULL ? 0u : row->reopens);
    closetool_put(text, "): ");
    closetool_put_str(text, reason);
    closetool_put_line(text, ".");
    closetool_put(text, "The package of ");
    closetool_put_month(text, month);
    closetool_put_line(text, " is out of date: fix the books, close the month again and send the new package.");
    return true;
}

bool closetool_reopen(closetool_run_t *run, const json_value_t *args, core_buf_t *text) {
    monthend_reopen_t command;
    core_str_t reason = core_str_from_cstr("");
    int32_t month = 0;
    closetool_arg_t given;
    if (!closetool_args_known(args, reopen_args, sizeof reopen_args / sizeof reopen_args[0], text)) return false;
    if (!closetool_month_needed(run, args, true, &month, text)) return false;
    given = closetool_arg_note(args, "reason", MONTHEND_REOPEN_NOTE_BYTES, &reason, text);
    if (given == CLOSETOOL_ARG_BAD) return false;
    if (given == CLOSETOOL_ARG_ABSENT) return closetool_required("reason", text);
    if (!monthend_month_closed(run->months, month)) return refuse_month(text, month, " is not closed");
    memset(&command, 0, sizeof command);
    command.month_day = month;
    command.person = run->caller;
    command.decided_utc = run->now_utc;
    memcpy(command.note, reason.ptr, reason.len);
    return answer_reopen(run, month, reason,
                         closetool_submit(run->ctx, MONTHEND_REOPEN, &command, sizeof command, MONTHEND_REOPENED),
                         text);
}
