#include <stdio.h>
#include <string.h>

#include "systems/money/bank/bank_ask/tests/bank_ask_model.h"

const model_time bank_ask_model_times[MODEL_TIMES] = {
    {INT64_MIN, 0, -1},
    {-1, 0, -1},
    {0, 0, -1},
    {1796041800000000, 20787, 20787},
    {1796077800000000, 20788, 20787},
    {1796032740000000, 20787, 20786},
    {1784106000000000, 20649, 20649},
    {4102383600000000, 47481, 47480},
    {4102434000000000, 47481, 47481},
    {4107585600000000, 47541, 47541},
    {946683000000000, 10957, 10956},
    {INT64_MAX, 84006, 84005},
};

static model_text text_area;

static const char date_rest[] = ": give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31.";

static void text_put(model_text *text, const char *part) {
    size_t length = strlen(part);
    if (text->length + length >= sizeof text->text) return;
    memcpy(text->text + text->length, part, length);
    text->length += length;
}

void bank_ask_model_fail(model_text *text, const char *message) {
    if (text->failed) return;
    text->failed = true;
    text_put(text, message);
}

void model_fail_day(model_text *text, const char *before, int64_t day, const char *after) {
    char shown[MODEL_DAY_JSON];
    int64_t kept = day < 0 ? 0 : day;
    if (text->failed) return;
    if (kept > 84005) kept = 84005;
    bank_ask_model_day_text(kept, shown, sizeof shown);
    bank_ask_model_fail(text, before);
    text_put(text, shown);
    text_put(text, after);
}

void model_fail_number(model_text *text, const char *before, uint64_t number, const char *after) {
    char shown[24];
    if (text->failed) return;
    snprintf(shown, sizeof shown, "%llu", (unsigned long long)number);
    bank_ask_model_fail(text, before);
    text_put(text, shown);
    text_put(text, after);
}

static void fail_named(model_text *text, const char *name, const char *rest) {
    if (text->failed) return;
    bank_ask_model_fail(text, name);
    text_put(text, rest);
}

static void date_checked(model_text *text, const model_pick *date, const char *name) {
    if (date->shape == MODEL_WRONG) fail_named(text, name, date_rest);
}

void model_unknown(model_text *text, const model_call *call) {
    if (call->unknown == NULL || text->failed) return;
    bank_ask_model_fail(text, "unknown argument: ");
    text_put(text, call->unknown->shown);
    text_put(text, ".");
}

static model_text *fresh_text(void) {
    memset(&text_area, 0, sizeof text_area);
    return &text_area;
}

void bank_ask_model_put(model_expect *want, uint16_t kind, const void *fixed, size_t fixed_bytes) {
    memset(want, 0, sizeof *want);
    want->kind = kind;
    want->bytes = (uint32_t)fixed_bytes;
    memcpy(want->payload, fixed, fixed_bytes);
}

void bank_ask_model_append(model_expect *want, const char *text, size_t length) {
    if (length == 0u || want->bytes + length > sizeof want->payload) return;
    memcpy(want->payload + want->bytes, text, length);
    want->bytes += (uint32_t)length;
}

void model_put_requests(model_expect *want, const call_request *prefix, bank_answered_requests *answered,
                        const model_text *text) {
    answered->call = *prefix;
    answered->text_bytes = (uint16_t)text->length;
    bank_ask_model_put(want, BANK_ANSWERED_REQUESTS, answered, sizeof *answered);
    bank_ask_model_append(want, text->text, text->length);
}

static void put_card(model_expect *want, const call_request *prefix, bank_answered_card *answered,
                     const model_text *text) {
    answered->call = *prefix;
    answered->text_bytes = (uint16_t)text->length;
    bank_ask_model_put(want, BANK_ANSWERED_CARD, answered, sizeof *answered);
    bank_ask_model_append(want, text->text, text->length);
}

static int64_t kept_day(int64_t day) {
    if (day < 0) return 0;
    return day > BANK_DAY_MAX ? BANK_DAY_MAX : day;
}

static void card_span(const model_call *call, const model_world *world, int64_t span[2]) {
    bool from_given = call->dates[MODEL_FROM].shape == MODEL_GOOD;
    bool until_given = call->dates[MODEL_UNTIL].shape == MODEL_GOOD;
    int64_t tonight = kept_day(world->tonight);
    span[0] = call->dates[MODEL_FROM].number;
    span[1] = call->dates[MODEL_UNTIL].number;
    if (from_given && !until_given) {
        span[1] = span[0] + 6;
        if (span[0] <= tonight && span[1] > tonight) span[1] = tonight;
    } else if (!from_given && until_given) {
        span[0] = span[1] - 6;
    } else if (!from_given) {
        span[0] = tonight - 6;
        span[1] = tonight;
    }
    if (span[0] < BANK_DAY_MIN) span[0] = BANK_DAY_MIN;
    if (span[1] > BANK_DAY_MAX) span[1] = BANK_DAY_MAX;
}

static void card_checked(const model_call *call, const model_world *world, model_text *text, int64_t span[2]) {
    bool ranged = call->dates[MODEL_FROM].shape != MODEL_ABSENT || call->dates[MODEL_UNTIL].shape != MODEL_ABSENT;
    if (call->dates[MODEL_DATE].shape != MODEL_ABSENT) {
        if (ranged) bank_ask_model_fail(text, "date: give either date or from_date and to_date.");
        return;
    }
    card_span(call, world, span);
    if (span[1] < span[0]) bank_ask_model_fail(text, "to_date: must not be before from_date.");
    if (span[1] - span[0] >= 62) bank_ask_model_fail(text, "to_date: give at most 62 nights from from_date.");
}

static void card_income(const model_call *call, const call_request *prefix, const model_world *world,
                        model_expect *want) {
    bank_answered_card answered;
    model_text *text = fresh_text();
    int64_t span[2] = {0, 0};
    memset(&answered, 0, sizeof answered);
    model_unknown(text, call);
    date_checked(text, &call->dates[MODEL_DATE], "date");
    date_checked(text, &call->dates[MODEL_FROM], "from_date");
    date_checked(text, &call->dates[MODEL_UNTIL], "to_date");
    if (!text->failed) card_checked(call, world, text, span);
    if (call->offset->shape == MODEL_WRONG) bank_ask_model_fail(text, "offset: give a whole number from 0 to 1024.");
    answered.outcome = text->failed ? BANK_OUTCOME_BAD_ARGUMENTS : BANK_OUTCOME_READ;
    if (!text->failed) {
        answered.night = (int32_t)call->dates[MODEL_DATE].number;
        answered.from_day = (int32_t)span[0];
        answered.to_day = (int32_t)span[1];
        answered.offset = (uint32_t)call->offset->number;
    }
    put_card(want, prefix, &answered, text);
}

static void wallet(const model_call *call, const call_request *prefix, const model_world *world, model_expect *want) {
    bank_answered_card answered;
    model_text *text = fresh_text();
    const model_pick *from = &call->dates[MODEL_WALLET_FROM];
    const model_pick *until = &call->dates[MODEL_WALLET_UNTIL];
    int64_t first = from->shape == MODEL_GOOD ? from->number : BANK_DAY_MIN;
    int64_t last = until->shape == MODEL_GOOD ? until->number : kept_day(world->today);
    memset(&answered, 0, sizeof answered);
    model_unknown(text, call);
    if (call->archived->shape == MODEL_WRONG) bank_ask_model_fail(text, "include_archived: give true or false.");
    date_checked(text, from, "from_date");
    date_checked(text, until, "to_date");
    if (last < first) bank_ask_model_fail(text, "to_date: must not be before from_date.");
    answered.outcome = text->failed ? BANK_OUTCOME_BAD_ARGUMENTS : BANK_OUTCOME_READ;
    if (!text->failed) {
        answered.from_day = (int32_t)first;
        answered.to_day = (int32_t)last;
        answered.include_archived = (uint8_t)call->archived->number;
        answered.dates_given = (uint8_t)((from->shape == MODEL_GOOD ? BANK_DATES_FROM : 0) |
                                         (until->shape == MODEL_GOOD ? BANK_DATES_TO : 0));
    }
    put_card(want, prefix, &answered, text);
}

static uint32_t requests_used(const money_bank_bank *bank) {
    return bank->n_requests < MONEY_BANK_REQUESTS_CAP ? bank->n_requests : MONEY_BANK_REQUESTS_CAP;
}

static uint32_t request_checked(const model_call *call, const model_world *world, model_text *text, bool required) {
    const model_pick *request = call->request;
    if (request->shape == MODEL_ABSENT && required) bank_ask_model_fail(text, "request_id: required.");
    if (request->shape == MODEL_WRONG) bank_ask_model_fail(text, "request_id: give a whole number from 1 to 2048.");
    if (request->shape != MODEL_GOOD || text->failed) return 0;
    if ((uint64_t)request->number <= requests_used(world->bank)) return (uint32_t)request->number;
    model_fail_number(text, "request_id: no request ", (uint64_t)request->number, ".");
    return 0;
}

static void list_requests(const model_call *call, const call_request *prefix, const model_world *world,
                          model_expect *want) {
    bank_answered_requests answered;
    model_text *text = fresh_text();
    memset(&answered, 0, sizeof answered);
    model_unknown(text, call);
    if (call->status->shape == MODEL_WRONG) bank_ask_model_fail(text, "status: give open, paid, cancelled or all.");
    answered.request = request_checked(call, world, text, false);
    if (call->offset->shape == MODEL_WRONG) bank_ask_model_fail(text, "offset: give a whole number from 0 to 2048.");
    answered.outcome = text->failed ? BANK_OUTCOME_BAD_ARGUMENTS : BANK_OUTCOME_READ;
    if (!text->failed) {
        answered.status = call->status->shape == MODEL_GOOD ? (uint8_t)call->status->number : BANK_LIST_OPEN;
        answered.offset = (uint32_t)call->offset->number;
    } else {
        answered.request = 0;
    }
    model_put_requests(want, prefix, &answered, text);
}

static bool still_open(const call_request *prefix, const model_world *world, uint32_t request, model_expect *want) {
    const money_bank_request *record = &world->bank->request[request - 1u];
    bank_answered_requests answered;
    model_text *text = fresh_text();
    if (record->status == MONEY_BANK_REQUESTED) return true;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BANK_OUTCOME_REFUSED;
    answered.request = request;
    answered.refusal = BANK_REFUSAL_REQUEST_CANCELLED;
    if (record->status == MONEY_BANK_PAID) {
        answered.refusal = BANK_REFUSAL_REQUEST_PAID;
        answered.paid_day = record->paid_day >= BANK_DAY_MIN && record->paid_day <= BANK_DAY_MAX ? record->paid_day : 0;
    }
    model_put_requests(want, prefix, &answered, text);
    return false;
}

static void closing_refused(const call_request *prefix, model_text *text, model_expect *want) {
    bank_answered_requests answered;
    memset(&answered, 0, sizeof answered);
    answered.outcome = BANK_OUTCOME_BAD_ARGUMENTS;
    model_put_requests(want, prefix, &answered, text);
}

static int64_t paid_checked(const model_call *call, const model_world *world, model_text *text) {
    const model_pick *paid = &call->dates[MODEL_PAID];
    int64_t day = paid->shape == MODEL_GOOD ? paid->number : world->today;
    date_checked(text, paid, "paid_date");
    if (paid->shape != MODEL_WRONG && (day < (int64_t)world->today - 366 || day > world->today)) {
        model_fail_day(text, "paid_date: give a date from ", (int64_t)world->today - 366, " to today.");
    }
    return day;
}

static void mark_paid(const model_call *call, const call_request *prefix, const model_world *world, model_expect *want) {
    bank_answered_requests refused;
    bank_payreq_mark_paid paid;
    model_text *text = fresh_text();
    uint32_t request = 0;
    int64_t day = 0;
    model_unknown(text, call);
    request = request_checked(call, world, text, true);
    day = paid_checked(call, world, text);
    if (text->failed) {
        closing_refused(prefix, text, want);
        return;
    }
    if (!still_open(prefix, world, request, want)) return;
    memset(&refused, 0, sizeof refused);
    memset(&paid, 0, sizeof paid);
    paid.call = *prefix;
    paid.request = request;
    paid.paid_day = (int32_t)day;
    bank_ask_model_put(want, BANK_PAYREQ_MARK_PAID, &paid, sizeof paid);
    if (day >= BANK_DAY_MIN && day <= BANK_DAY_MAX) return;
    refused.outcome = BANK_OUTCOME_REFUSED;
    refused.request = request;
    refused.refusal = BANK_REFUSAL_NOT_VALID;
    refused.module_reason = BANK_PAYREQ_REJECT_BAD_DATE;
    model_put_requests(want, prefix, &refused, text);
}

static void cancel_request(const model_call *call, const call_request *prefix, const model_world *world,
                           model_expect *want) {
    bank_payreq_cancel cancel;
    model_text *text = fresh_text();
    uint32_t request = 0;
    model_unknown(text, call);
    request = request_checked(call, world, text, true);
    if (text->failed) {
        closing_refused(prefix, text, want);
        return;
    }
    if (!still_open(prefix, world, request, want)) return;
    memset(&cancel, 0, sizeof cancel);
    cancel.call = *prefix;
    cancel.request = request;
    bank_ask_model_put(want, BANK_PAYREQ_CANCEL, &cancel, sizeof cancel);
}

void bank_ask_model_expect_of(const model_call *call, const call_request *prefix, const model_world *world, model_expect *want) {
    if (call->tool == MODEL_CARD) card_income(call, prefix, world, want);
    else if (call->tool == MODEL_WALLET) wallet(call, prefix, world, want);
    else if (call->tool == MODEL_REQUEST) model_request_payment(call, prefix, world, want);
    else if (call->tool == MODEL_LIST) list_requests(call, prefix, world, want);
    else if (call->tool == MODEL_MARK) mark_paid(call, prefix, world, want);
    else cancel_request(call, prefix, world, want);
}
