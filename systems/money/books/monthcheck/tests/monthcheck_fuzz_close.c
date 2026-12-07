#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthcheck/tests/monthcheck_fuzz.h"

enum { HOUR_S = 3600, NOT_READY_ITEMS = 0xFF };

static const int64_t december_noon_s = 1796119200;
static const int64_t odd_times_us[] = {INT64_MIN, 0, 999999, -1000000, 9000000000000000000};

static books_answered answered;

void monthcheck_fuzz_time(fuzz_cursor *cursor) {
    uint8_t pick = monthcheck_fuzz_byte(cursor);
    if (pick >= 250u) {
        world_clock_us(odd_times_us[pick % (sizeof odd_times_us / sizeof odd_times_us[0])]);
        return;
    }
    world_time(december_noon_s + (int64_t)pick * 7 * HOUR_S + monthcheck_fuzz_byte(cursor));
}

static call_request call_of(fuzz_cursor *cursor) {
    call_request call;
    memset(&call, 0, sizeof call);
    call.ticket.conn = monthcheck_fuzz_word(cursor);
    call.ticket.person = monthcheck_fuzz_byte(cursor) < 240u ? WORLD_PERSON : 0u;
    call.ticket.tool = (uint16_t)(monthcheck_fuzz_byte(cursor) + 4u);
    call.ticket.caller = monthcheck_fuzz_byte(cursor);
    if (call.ticket.caller < 230u) call.ticket.caller = (uint8_t)(CALL_CALLER_PERSON + call.ticket.caller % 3u);
    call.ticket.reserved = monthcheck_fuzz_byte(cursor) < 245u ? 0u : 1u;
    call.address.system = monthcheck_fuzz_byte(cursor) < 240u ? MODEL_SYSTEM : (uint16_t)monthcheck_fuzz_word(cursor);
    call.address.slot = (uint16_t)(monthcheck_fuzz_byte(cursor) % 7u);
    call.args_bytes = monthcheck_fuzz_byte(cursor) < 240u ? 0u : monthcheck_fuzz_word(cursor);
    return call;
}

static books_monthend_close request_of(fuzz_cursor *cursor) {
    books_monthend_close request;
    memset(&request, 0, sizeof request);
    request.call = call_of(cursor);
    request.month_day = monthcheck_fuzz_month(cursor);
    request.reserved = monthcheck_fuzz_byte(cursor) < 240u ? 0u : monthcheck_fuzz_word(cursor);
    return request;
}

static void check_answer(const books_monthend_close *request, uint32_t index, uint8_t outcome) {
    const world_output *output = world_output_at(index);
    int32_t month_day = request->month_day >= 0 && request->month_day <= BOOKS_DAY_MAX ? request->month_day : 0;
    monthcheck_fuzz_require(output != NULL && output->kind == BOOKS_ANSWERED_STATUS && output->length == sizeof answered);
    memcpy(&answered, output->bytes, sizeof answered);
    monthcheck_fuzz_require(memcmp(&answered.call, &request->call, sizeof answered.call) == 0);
    monthcheck_fuzz_require(answered.month_day == month_day && answered.text_bytes == 0u && answered.outcome == outcome);
}

static int32_t ready_day(int32_t month_day) {
    return eutime_month_next(month_day) + (MODEL_CLOSE_FROM - 1);
}

static void check_done(const books_monthend_close *request, model_close rule) {
    books_monthend_closed closed;
    const world_output *output = world_output_at(0);
    monthcheck_fuzz_require(rule.first == 0u && rule.late == 0u && output->length == sizeof closed);
    memcpy(&closed, output->bytes, sizeof closed);
    monthcheck_fuzz_require(closed.month_day == request->month_day && closed.person == request->call.ticket.person);
    check_answer(request, 1, BOOKS_OUTCOME_DONE);
    monthcheck_fuzz_require(answered.reason == 0u && answered.not_ready == 0u);
    monthcheck_fuzz_require(answered.ready_day == ready_day(request->month_day));
    (void)world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_CLOSED, &closed, sizeof closed);
}

static bool reason_fits(uint8_t reason, model_close rule) {
    if (rule.first != 0u) return reason == rule.first;
    if (reason == BOOKS_MONTHEND_REJECT_BAD_MONTH || reason == BOOKS_MONTHEND_REJECT_NOT_MARKED) return true;
    return rule.late != 0u && reason == rule.late;
}

static void check_mask(uint8_t reason, model_close rule, int32_t month_day) {
    bool listed = reason == BOOKS_MONTHEND_REJECT_NOT_MARKED;
    if (listed) monthcheck_fuzz_require(answered.not_ready != 0u && answered.not_ready <= NOT_READY_ITEMS);
    if (!listed) monthcheck_fuzz_require(answered.not_ready == 0u);
    monthcheck_fuzz_require(answered.ready_day == (rule.first == 0u ? ready_day(month_day) : 0));
}

static void check_refused(const books_monthend_close *request, model_close rule) {
    books_monthend_rejected rejected;
    const world_output *output = world_output_at(0);
    monthcheck_fuzz_require(output->kind == BOOKS_MONTHEND_REJECTED && output->length == sizeof rejected);
    memcpy(&rejected, output->bytes, sizeof rejected);
    monthcheck_fuzz_require(rejected.request == BOOKS_REQUEST_MONTHEND_CLOSE && rejected.month_day == request->month_day);
    monthcheck_fuzz_require(rejected.item == 0u && reason_fits(rejected.reason, rule));
    check_answer(request, 1, BOOKS_OUTCOME_REFUSED);
    monthcheck_fuzz_require(answered.reason == rejected.reason);
    check_mask(rejected.reason, rule, request->month_day);
    (void)world_fold(WORLD_TO_MONTHS, BOOKS_MONTHEND_REJECTED, &rejected, sizeof rejected);
}

void close_request(fuzz_cursor *cursor) {
    books_monthend_close request = request_of(cursor);
    model_close rule;
    uint32_t count;
    monthcheck_fuzz_time(cursor);
    rule = model_close_rule(&world_now()->monthend.months, &request, world_time_us());
    count = world_send(BOOKS_MONTHEND_CLOSE, &request, sizeof request);
    if (!monthcheck_model_call_holds(&request.call)) {
        monthcheck_fuzz_require(count == 0u);
        return;
    }
    if (count == 1u) {
        monthcheck_fuzz_require(rule.first == 0u);
        check_answer(&request, 0, BOOKS_OUTCOME_BROKEN);
        return;
    }
    monthcheck_fuzz_require(count == 2u);
    if (world_output_at(0)->kind == BOOKS_MONTHEND_CLOSED) {
        check_done(&request, rule);
        return;
    }
    check_refused(&request, rule);
}
