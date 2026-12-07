#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/tests/payreq_bench.h"

enum { PAYLOAD_BYTES = 512, MICROSECONDS = 1000000 };

const char bench_iban_bg[] = "BG92PRQX40017766554433";
const char bench_iban_de[] = "DE26700222004400556677";
const char bench_iban_nl[] = "NL62TSTB0123987654";
const char bench_iban_longest[] = "MT55PRQX99001234567890ABCDEFGHIJKL";
const char payreq_bench_reason[] = "Sound rental for June";

static _Alignas(8) unsigned char packed[PAYLOAD_BYTES];

int64_t bench_us(int64_t seconds) {
    return seconds * MICROSECONDS;
}

int32_t payreq_bench_today(void) {
    return eutime_local_day(BENCH_NOW_S, PAYREQ_UTC_OFFSET_S);
}

int32_t bench_tonight(int64_t now_s) {
    return eutime_night(now_s, PAYREQ_UTC_OFFSET_S);
}

int64_t bench_night_start(int32_t night) {
    return eutime_night_start_utc(night, PAYREQ_UTC_OFFSET_S);
}

int64_t payreq_bench_day_start(int32_t day) {
    return eutime_local_to_utc(day, 0, PAYREQ_UTC_OFFSET_S);
}

call_request payreq_bench_call(void) {
    call_request call = {.ticket = {.conn = 41, .person = BENCH_PERSON, .tool = 2, .caller = CALL_CALLER_PERSON},
                         .starts = 3, .address = {.system = BENCH_SYSTEM, .slot = 3}, .args_bytes = 60};
    return call;
}

bank_payreq_request payreq_bench_request(int32_t amount_cents, int32_t due_day, const char *iban) {
    bank_payreq_request request;
    size_t length = strlen(iban);
    memset(&request, 0, sizeof request);
    request.call = payreq_bench_call();
    request.amount_cents = amount_cents;
    request.due_day = due_day;
    request.iban_len = (uint8_t)length;
    memcpy(request.iban, iban, length < sizeof request.iban ? length : sizeof request.iban);
    return request;
}

uint32_t bench_pack_request(const bank_payreq_request *request, const char *reason, unsigned char *out) {
    bank_payreq_request made = *request;
    uint32_t length = (uint32_t)strlen(reason);
    if (made.reason_len == 0) made.reason_len = (uint16_t)length;
    memcpy(out, &made, sizeof made);
    memcpy(out + sizeof made, reason, length);
    return (uint32_t)sizeof made + length;
}

evtest_rc bench_ask_at(const bank_payreq_request *request, const char *reason, int64_t time_us) {
    uint32_t bytes = bench_pack_request(request, reason, packed);
    return payreq_bench_step_at(BANK_PAYREQ_REQUEST, packed, bytes, time_us);
}

evtest_rc payreq_bench_ask(const bank_payreq_request *request, const char *reason, bool stored) {
    evtest_event event = {.kind = BANK_PAYREQ_REQUEST, .payload = packed, .time_us = bench_us(BENCH_NOW_S),
                          .stored = stored};
    event.len = bench_pack_request(request, reason, packed);
    return evtest_kit_step(payreq_bench_kit(), &event);
}

uint32_t bench_open_due(int32_t due_day) {
    bank_payreq_request request = payreq_bench_request(BENCH_AMOUNT, due_day, bench_iban_bg);
    bank_answered_requests answered;
    if (payreq_bench_ask(&request, payreq_bench_reason, false) != EVTEST_OK || !payreq_bench_answered(&answered)) return 0;
    return answered.outcome == BANK_OUTCOME_DONE ? answered.request : 0u;
}

evtest_rc payreq_bench_mark(uint32_t request, int32_t paid_day, bool stored) {
    bank_payreq_mark_paid paid = {.call = payreq_bench_call(), .request = request, .paid_day = paid_day};
    evtest_event event = {.kind = BANK_PAYREQ_MARK_PAID, .len = sizeof paid, .payload = &paid,
                          .time_us = bench_us(BENCH_NOW_S + 600), .stored = stored};
    return evtest_kit_step(payreq_bench_kit(), &event);
}

evtest_rc payreq_bench_cancel(uint32_t request, bool stored) {
    bank_payreq_cancel cancel = {.call = payreq_bench_call(), .request = request};
    evtest_event event = {.kind = BANK_PAYREQ_CANCEL, .len = sizeof cancel, .payload = &cancel,
                          .time_us = bench_us(BENCH_NOW_S + 900), .stored = stored};
    return evtest_kit_step(payreq_bench_kit(), &event);
}

evtest_rc payreq_bench_step_at(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = time_us, .stored = false};
    return evtest_kit_step(payreq_bench_kit(), &event);
}

evtest_rc payreq_bench_tick(int64_t now_s) {
    clock_tick tick = {.missed = 0, .reserved = 0};
    return payreq_bench_step_at(BANK_CLOCK_TICK, &tick, sizeof tick, bench_us(now_s));
}

evtest_rc payreq_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, bool stored) {
    evtest_event event = {.kind = kind, .len = bytes, .payload = payload, .time_us = bench_us(BENCH_NOW_S),
                          .stored = stored};
    return evtest_kit_fold(payreq_bench_kit(), &event);
}
