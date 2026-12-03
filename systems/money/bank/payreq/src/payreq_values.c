#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/src/payreq_inner.h"

enum { PAYREQ_NUMBER_BYTES = 4, PAYREQ_BYTE_BITS = 8 };

bool payreq_zero(const void *bytes, size_t count) {
    const unsigned char *byte = bytes;
    for (size_t index = 0; index < count; index++) {
        if (byte[index] != 0) return false;
    }
    return true;
}

bool payreq_call_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    if (call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->address.system < 1u || call->address.system > CALL_SYSTEM_MAX) return false;
    return call->address.slot >= 1u && call->address.slot <= CALL_SLOT_MAX;
}

bool payreq_now_s(const ev_head *head, int64_t *now_s) {
    *now_s = 0;
    if (!ev_time_known(head) || head->time_us < PAYREQ_MICROSECONDS) return false;
    *now_s = head->time_us / PAYREQ_MICROSECONDS;
    return true;
}

bool payreq_day_in_range(int32_t day) {
    return day >= BANK_DAY_MIN && day <= BANK_DAY_MAX;
}

int32_t payreq_local_day(int64_t utc) {
    return eutime_local_day(utc, PAYREQ_UTC_OFFSET_S);
}

uint32_t payreq_echo_request(uint32_t request) {
    return request <= BANK_REQUESTS_MAX ? request : 0u;
}

int32_t payreq_echo_day(int32_t day) {
    return day >= 0 && day <= BANK_DAY_MAX ? day : 0;
}

bool payreq_difference(int64_t left, int64_t right, int64_t *difference) {
    *difference = 0;
    if (right < 0 && left > INT64_MAX + right) return false;
    if (right > 0 && left < INT64_MIN + right) return false;
    *difference = left - right;
    return true;
}

void payreq_subject_put(uint8_t subject[BANK_SUBJECT_BYTES], uint32_t number) {
    memset(subject, 0, BANK_SUBJECT_BYTES);
    for (uint32_t index = 0; index < PAYREQ_NUMBER_BYTES; index++) {
        subject[index] = (uint8_t)(number >> (PAYREQ_BYTE_BITS * index));
    }
}

bool payreq_subject_get(const uint8_t subject[BANK_SUBJECT_BYTES], uint32_t *number) {
    uint32_t value = 0;
    *number = 0;
    if (!payreq_zero(subject + PAYREQ_NUMBER_BYTES, BANK_SUBJECT_BYTES - PAYREQ_NUMBER_BYTES)) return false;
    for (uint32_t index = 0; index < PAYREQ_NUMBER_BYTES; index++) {
        value |= (uint32_t)subject[index] << (PAYREQ_BYTE_BITS * index);
    }
    *number = value;
    return true;
}
