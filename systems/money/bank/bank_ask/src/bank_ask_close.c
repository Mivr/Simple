#include <stdbool.h>
#include <stdint.h>

#include "lib/view/argday/argday.h"
#include "systems/money/bank/bank_ask/src/bank_ask_glue.h"

static const char *const bank_ask_mark_names[] = {"request_id", "paid_date"};
static const char *const bank_ask_cancel_names[] = {"request_id"};

static const args_field bank_ask_closed_request_field = {.name = "request_id", .missing = "request_id: required.",
                                                         .wrong = "request_id: give a whole number from 1 to 2048.",
                                                         .bad = NULL, .low = 1, .high = BANK_REQUESTS_MAX};

static const args_field bank_ask_paid_field = {
    .name = "paid_date", .missing = NULL,
    .wrong = "paid_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.", .bad = NULL, .low = 0,
    .high = 0};

static void bank_ask_paid_day(const bank_ask_run *run, int32_t *paid_day) {
    int64_t first = (int64_t)run->today - BANK_ASK_PAID_DAYS_BACK;
    args_rc given = argday_day_2000(run->reader, &bank_ask_paid_field, paid_day);
    if (given == ARGS_FAILED) return;
    if (given == ARGS_ABSENT) *paid_day = run->today;
    if ((int64_t)*paid_day >= first && *paid_day <= run->today) return;
    args_fail(run->reader, "paid_date: give a date from ");
    bank_ask_put_day(run->reader->text, first);
    core_buf_put_str(run->reader->text, core_str_from_cstr(" to today."));
}

static bool bank_ask_still_open(const bank_ask_run *run, uint32_t request) {
    const money_bank_request *record = money_bank_request_of(run->books->bank, request);
    bank_answered_requests answered = {.outcome = BANK_OUTCOME_REFUSED, .request = request};
    if (record == NULL || record->status == MONEY_BANK_REQUESTED) return true;
    answered.refusal = BANK_REFUSAL_REQUEST_CANCELLED;
    if (record->status == MONEY_BANK_PAID) {
        answered.refusal = BANK_REFUSAL_REQUEST_PAID;
        answered.paid_day = bank_ask_day_or_zero(record->paid_day);
    }
    bank_ask_answer_requests(run, &answered, (core_str_t){NULL, 0});
    return false;
}

static void bank_ask_bad_paid_day(const bank_ask_run *run, uint32_t request) {
    bank_answered_requests answered = {.outcome = BANK_OUTCOME_REFUSED, .request = request,
                                       .refusal = BANK_REFUSAL_NOT_VALID,
                                       .module_reason = BANK_PAYREQ_REJECT_BAD_DATE};
    bank_ask_answer_requests(run, &answered, (core_str_t){NULL, 0});
}

void bank_ask_mark_paid(const bank_ask_run *run) {
    bank_payreq_mark_paid paid = {.call = *run->call, .request = 0, .paid_day = 0};
    bank_ask_known(run, bank_ask_mark_names, 2);
    paid.request = bank_ask_request_id(run, &bank_ask_closed_request_field);
    bank_ask_paid_day(run, &paid.paid_day);
    if (bank_ask_refused(run) || !bank_ask_still_open(run, paid.request)) return;
    if (bank_ask_day_or_zero(paid.paid_day) == 0) {
        bank_ask_bad_paid_day(run, paid.request);
        return;
    }
    (void)bank_ask_emit_bank_payreq_mark_paid(run->out, &paid);
}

void bank_ask_cancel_request(const bank_ask_run *run) {
    bank_payreq_cancel cancel = {.call = *run->call, .request = 0, .reserved = 0};
    bank_ask_known(run, bank_ask_cancel_names, 1);
    cancel.request = bank_ask_request_id(run, &bank_ask_closed_request_field);
    if (bank_ask_refused(run) || !bank_ask_still_open(run, cancel.request)) return;
    (void)bank_ask_emit_bank_payreq_cancel(run->out, &cancel);
}
