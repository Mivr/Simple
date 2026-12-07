#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/bank/payreq/tests/payreq_fuzz_input.h"

enum { MILLION = 1000000, SMALL_IDS = 8, BYTE_BITS = 8 };

uint8_t payreq_fuzz_byte(fuzz_reader *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

uint32_t fuzz_u32(fuzz_reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value |= (uint32_t)payreq_fuzz_byte(input) << (BYTE_BITS * index);
    return value;
}

int64_t fuzz_i64(fuzz_reader *input) {
    uint64_t value = (uint64_t)fuzz_u32(input);
    value |= (uint64_t)fuzz_u32(input) << 32;
    return (int64_t)value;
}

int64_t payreq_fuzz_time_us(fuzz_reader *input) {
    static const int64_t picks[] = {INT64_MIN, 0, 999999, 1000000, ((int64_t)UINT32_MAX + 1) * MILLION, INT64_MAX};
    uint8_t choice = payreq_fuzz_byte(input) % 16u;
    uint8_t step = payreq_fuzz_byte(input);
    if (choice >= 9u && choice < 15u) return picks[choice - 9u];
    if (choice == 15u) return fuzz_i64(input);
    return ((int64_t)BENCH_NOW_S + (int64_t)step * BENCH_DAY_S / 8) * MILLION;
}

static int32_t today_of(int64_t time_us) {
    int64_t now_s = 0;
    if (!model_now_s(time_us, &now_s)) now_s = BENCH_NOW_S;
    return eutime_local_day(now_s, PAYREQ_UTC_OFFSET_S);
}

int32_t payreq_fuzz_day(fuzz_reader *input, int64_t time_us) {
    static const int32_t picks[] = {BANK_DAY_MIN - 1, BANK_DAY_MIN, BANK_DAY_MAX, BANK_DAY_MAX + 1, INT32_MIN, INT32_MAX};
    uint8_t choice = payreq_fuzz_byte(input) % 16u;
    int32_t today = today_of(time_us);
    if (choice >= 9u && choice < 15u) return picks[choice - 9u];
    if (choice == 15u) return (int32_t)fuzz_u32(input);
    return today + (int32_t)(choice % 3u) - (choice < 3u ? 0 : 1);
}

int64_t payreq_fuzz_cents(fuzz_reader *input) {
    static const int64_t picks[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 100, 101, BANK_REQUEST_MAX_CENTS,
                                    BANK_REQUEST_MAX_CENTS + 1, INT32_MAX, INT32_MIN, INT64_MAX - 1, INT64_MAX};
    uint8_t choice = payreq_fuzz_byte(input) % 16u;
    if (choice < 13u) return picks[choice];
    return choice == 13u ? fuzz_i64(input) : (int64_t)(fuzz_u32(input) % 100000u);
}

uint32_t fuzz_request_id(fuzz_reader *input) {
    static const uint32_t picks[] = {0, BANK_REQUESTS_MAX - 1u, BANK_REQUESTS_MAX, BANK_REQUESTS_MAX + 1u, UINT32_MAX};
    uint8_t choice = payreq_fuzz_byte(input) % 12u;
    if (choice >= 6u && choice < 11u) return picks[choice - 6u];
    return choice == 11u ? fuzz_u32(input) : payreq_fuzz_byte(input) % SMALL_IDS + 1u;
}

uint32_t fuzz_invoice_id(fuzz_reader *input) {
    static const uint32_t picks[] = {0, INVOICES_ID_MAX, INVOICES_ID_MAX + 1u, UINT32_MAX};
    uint8_t choice = payreq_fuzz_byte(input) % 10u;
    if (choice >= 5u && choice < 9u) return picks[choice - 5u];
    return choice == 9u ? fuzz_u32(input) : payreq_fuzz_byte(input) % SMALL_IDS + 1u;
}

void payreq_fuzz_subject(fuzz_reader *input, uint16_t kind, uint8_t subject[BANK_SUBJECT_BYTES]) {
    uint8_t choice = payreq_fuzz_byte(input) % 10u;
    uint32_t number = kind == BANK_NOTIFY_CARD_GAP ? (uint32_t)today_of(payreq_fuzz_time_us(input)) - payreq_fuzz_byte(input) % 16u
                                                   : fuzz_request_id(input);
    memset(subject, 0, BANK_SUBJECT_BYTES);
    if (choice == 1u) number = BANK_DAY_MIN - 1u + payreq_fuzz_byte(input) % 2u;
    if (choice == 2u) number = BANK_DAY_MAX + payreq_fuzz_byte(input) % 2u;
    memcpy(subject, &number, sizeof number);
    if (choice == 3u) subject[BANK_SUBJECT_BYTES - 1u] = 1;
    if (choice == 4u) memset(subject, 0xFF, BANK_SUBJECT_BYTES);
}

uint16_t fuzz_notify_kind(fuzz_reader *input) {
    static const uint16_t picks[] = {BANK_NOTIFY_PAYMENT_OVERDUE, BANK_NOTIFY_CARD_GAP, NOTIFY_KIND_FIRST,
                                     NOTIFY_KIND_LAST, 0x0C03, 0x0D01};
    uint8_t choice = payreq_fuzz_byte(input) % 10u;
    return picks[choice < 6u ? choice % 2u : choice - 4u];
}

uint32_t fuzz_text(fuzz_reader *input, char *text) {
    uint8_t choice = payreq_fuzz_byte(input) % 10u;
    uint32_t bytes = choice == 7u ? 0u : choice == 8u ? BANK_REASON_MAX : choice == 9u ? BANK_REASON_MAX + 1u
                                                                                     : payreq_fuzz_byte(input) % 40u + 1u;
    for (uint32_t index = 0; index < bytes && index < FUZZ_TEXT_MAX; index++) text[index] = (char)payreq_fuzz_byte(input);
    return bytes;
}
