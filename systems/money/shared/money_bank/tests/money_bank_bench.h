#ifndef SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_BENCH_H
#define SYSTEMS_MONEY_SHARED_MONEY_BANK_TESTS_MONEY_BANK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/shared/money_bank/money_bank.h"

enum {
    MONEY_BANK_BENCH_NIGHT = 20792,
    MONEY_BANK_BENCH_EVENING_S = 36000,
    MONEY_BANK_BENCH_PERSON = 7,
    MONEY_BANK_BENCH_NOW_S = 1795000000
};

typedef struct money_bank_bench_given_request {
    uint32_t request;
    int32_t amount_cents;
    int32_t due_day;
    const char *reason;
} money_bank_bench_given_request;

extern const char money_bank_bench_iban[];

bool money_bank_bench_open(void);
evtest_kit *money_bank_bench_kit(void);
const money_bank_bank *money_bank_bench_bank(void);
void money_bank_bench_refusing(bool value);
evtest_rc money_bank_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored);
evtest_rc money_bank_bench_step(uint16_t kind, const void *bytes, uint32_t length);

int64_t money_bank_bench_start(int32_t night);
int64_t money_bank_bench_evening(int32_t night);
void money_bank_bench_id(uint8_t sale_id[BANK_ID_BYTES], uint32_t number);
bank_cardpay_sale money_bank_bench_sale(uint32_t number, int32_t night, int32_t amount_cents);
bank_cardpay_sale money_bank_bench_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents);
evtest_rc money_bank_bench_put_sale(const bank_cardpay_sale *sale);
evtest_rc money_bank_bench_put_mark(int64_t up_to_utc);
evtest_rc money_bank_bench_put_rejected(int32_t night, uint8_t reason);

bank_payreq_added money_bank_bench_request(const money_bank_bench_given_request *given);
uint32_t money_bank_bench_pack_added(const money_bank_bench_given_request *given, unsigned char *out);
evtest_rc money_bank_bench_put_added(const money_bank_bench_given_request *given);
evtest_rc money_bank_bench_put_added_step(const money_bank_bench_given_request *given);
bank_payreq_payment_marked money_bank_bench_paid(uint32_t request, int32_t paid_day);
bank_payreq_cancel_recorded money_bank_bench_cancelled(uint32_t request);
evtest_rc money_bank_bench_put_paid(uint32_t request, int32_t paid_day);
evtest_rc money_bank_bench_put_cancelled(uint32_t request);
evtest_rc money_bank_bench_put_request_rejected(void);

money_bank_bank *money_bank_bench_direct(void);
void money_bank_bench_direct_reset(void);
bool money_bank_bench_direct_fold(uint16_t kind, const void *bytes, uint32_t length);
bool money_bank_bench_direct_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us);
bool money_bank_bench_direct_sale(const bank_cardpay_sale *sale);
bool money_bank_bench_direct_mark(int64_t up_to_utc);
bool money_bank_bench_direct_added(const money_bank_bench_given_request *given);
uint32_t money_bank_bench_direct_open(int32_t amount_cents, int32_t due_day, const char *reason);

int32_t money_bank_bench_today(void);
bool money_bank_bench_is(core_str_t value, const char *expected);

#endif
