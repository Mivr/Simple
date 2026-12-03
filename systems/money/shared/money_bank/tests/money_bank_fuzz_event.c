#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_bank/tests/money_bank_fuzz_event.h"

static const char *const ibans[] = {
    "BG92PRQX40017766554433", "DE26700222004400556677", "NL62TSTB0123987654", "MT55PRQX99001234567890ABCDEFGHIJKL",
    "BG92PRQX40017766554434", "bg92prqx40017766554433", "BG92", "",
};

static int32_t pick_night(uint8_t mode) {
    static const int32_t nights[] = {20792, 20793, 20794, 20795, 10957, 47481, 10956, 47482, 0, INT32_MAX};
    return nights[mode % 10u];
}

static int64_t pick_utc(uint8_t mode, int32_t night) {
    static const int64_t odd[] = {0, INT64_MAX, -1, 1};
    if (mode % 8u < 4u) return odd[mode % 4u];
    if (mode % 8u == 4u) return eutime_night_start_utc(night < INT32_MAX ? night + 1 : night, 7200) + 5;
    return eutime_night_start_utc(night, 7200) + 36000 + mode;
}

static int32_t pick_amount(uint8_t mode) {
    static const int32_t amounts[] = {100, -100, 4250, 10000000, -10000000, 10000001, -10000001, INT32_MIN, INT32_MAX, 0};
    return amounts[mode % 10u];
}

static void build_sale(const uint8_t *record, model_fact *fact) {
    bank_cardpay_sale sale;
    memset(&sale, 0, sizeof sale);
    if (record[2] % 16u != 0) money_bank_bench_id(sale.sale_id, 1u + record[1] % 12u);
    sale.night = pick_night(record[3]);
    sale.ins_utc = pick_utc(record[4], sale.night);
    sale.status = record[5] % 9u;
    sale.flags = record[6] % 8u;
    sale.type = record[7] % 8u;
    sale.reserved = record[8] % 16u == 0 ? 1u : 0u;
    sale.amount_cents = pick_amount(record[9]);
    sale.tip_cents = record[10] % 4u == 0 ? -1 : (int32_t)(record[10] % 4u) * (sale.amount_cents / 4);
    sale.commission_cents = record[11] % 5u == 0 ? -1 : (int32_t)(record[11] % 5u) * 3;
    if (record[12] % 16u == 0) sale.commission_cents = 10000001;
    fact->kind = BANK_CARDPAY_SALE_SET;
    fact->length = sizeof sale;
    memcpy(fact->bytes, &sale, sizeof sale);
}

static void build_mark(const uint8_t *record, model_fact *fact) {
    static const int64_t marks[] = {1, 0, -1, 1795000000, 4102480799LL, 4102480800LL, INT64_MAX, INT64_MIN};
    bank_cardpay_mark mark = {.up_to_utc = record[1] % 4u == 0 ? marks[record[2] % 8u]
                                                                 : eutime_night_start_utc(pick_night(record[2]), 7200) + record[3]};
    fact->kind = BANK_CARDPAY_TAKEN_UP_TO;
    fact->length = sizeof mark;
    memcpy(fact->bytes, &mark, sizeof mark);
}

static void build_rejected(const uint8_t *record, model_fact *fact) {
    bank_cardpay_rejected rejected = {.night = pick_night(record[1]), .command = record[2], .reason = record[3] % 8u};
    money_bank_bench_id(rejected.sale, 1u + record[4] % 12u);
    fact->kind = BANK_CARDPAY_REJECTED;
    fact->length = sizeof rejected;
    memcpy(fact->bytes, &rejected, sizeof rejected);
}

static uint32_t pick_request(uint8_t mode, uint32_t known) {
    const uint32_t picks[] = {known + 1u, known + 1u, known + 1u, known + 2u, 0u, 2048u, 2049u, 1u, known, UINT32_MAX};
    return picks[mode % 10u];
}

static void build_added(const uint8_t *record, uint32_t known, model_fact *fact) {
    static const uint16_t lengths[] = {0, 3, 12, 140, 141, 70, 1, 139};
    static const int32_t days[] = {20800, 10957, 47481, 47482, 10956, 20792};
    static const int32_t amounts[] = {1, 7300, 10000000, 10000001, 0, -1, 4250};
    bank_payreq_added added;
    const char *iban = ibans[record[7] % 8u];
    memset(&added, 0, sizeof added);
    added.request = pick_request(record[1], known);
    added.requested_by = record[2] % 8u == 0 ? 0u : 7u;
    added.amount_cents = amounts[record[3] % 7u];
    added.due_day = days[record[4] % 6u];
    added.reason_len = lengths[record[5] % 8u];
    added.text_missing = ((added.reason_len == 0) != (record[6] % 16u == 0)) ? 1u : 0u;
    added.iban_len = record[8] % 16u == 0 ? (uint8_t)(strlen(iban) + 1u) : (uint8_t)strlen(iban);
    memcpy(added.iban, iban, strlen(iban));
    added.iban[BANK_IBAN_MAX - 1u] = record[9] % 32u == 0 ? 'A' : added.iban[BANK_IBAN_MAX - 1u];
    added.reserved[1] = record[10] % 32u == 0 ? 1u : 0u;
    fact->kind = BANK_PAYREQ_ADDED;
    fact->length = (uint32_t)sizeof added + added.reason_len + (record[11] % 16u == 0 ? 1u : 0u);
    memcpy(fact->bytes, &added, sizeof added);
    memset(fact->bytes + sizeof added, 'a' + (int)(record[12] % 3u), sizeof fact->bytes - sizeof added);
}

static void build_paid(const uint8_t *record, uint32_t known, model_fact *fact) {
    static const int32_t days[] = {20792, 10957, 47481, 0, 20800};
    bank_payreq_payment_marked paid;
    memset(&paid, 0, sizeof paid);
    paid.request = pick_request(record[1], known > 0 ? known - 1u : 0u);
    paid.marked_by = record[2] % 8u == 0 ? 0u : 8u;
    paid.paid_day = days[record[3] % 5u];
    paid.paid_by = record[4] % 4u;
    if (record[5] % 2u == 0) memset(paid.txn, 0x33, sizeof paid.txn);
    paid.reserved[2] = record[6] % 32u == 0 ? 1u : 0u;
    fact->kind = BANK_PAYREQ_PAYMENT_MARKED;
    fact->length = sizeof paid;
    memcpy(fact->bytes, &paid, sizeof paid);
}

static void build_closing(const uint8_t *record, uint32_t known, model_fact *fact) {
    bank_payreq_cancel_recorded cancelled = {.request = pick_request(record[1], known > 0 ? known - 1u : 0u),
                                             .cancelled_by = record[2] % 8u == 0 ? 0u : 9u};
    bank_payreq_rejected rejected = {.request = record[1], .command = record[2], .reason = record[3]};
    if (record[3] % 2u == 0) {
        fact->kind = BANK_PAYREQ_CANCEL_RECORDED;
        fact->length = sizeof cancelled;
        memcpy(fact->bytes, &cancelled, sizeof cancelled);
        return;
    }
    fact->kind = BANK_PAYREQ_REJECTED;
    fact->length = sizeof rejected;
    memcpy(fact->bytes, &rejected, sizeof rejected);
}

void fuzz_event_build(const uint8_t *record, uint32_t known_requests, model_fact *fact) {
    static const int64_t times[] = {1795000000000000LL, INT64_MIN, 0, 1500000, -1500000, INT64_MAX, 1000000};
    memset(fact, 0, sizeof *fact);
    fact->time_us = times[record[13] % 7u];
    switch (record[0] % FUZZ_OP_KINDS) {
    case 0:
    case 1: build_sale(record, fact); break;
    case 2: build_mark(record, fact); break;
    case 3: build_rejected(record, fact); break;
    case 4: build_added(record, known_requests, fact); break;
    case 5: build_paid(record, known_requests, fact); break;
    default: build_closing(record, known_requests, fact); break;
    }
}

bool fuzz_event_layout_ok(const model_fact *fact) {
    bank_payreq_added added;
    if (fact->kind != BANK_PAYREQ_ADDED) return true;
    memcpy(&added, fact->bytes, sizeof added);
    return fact->length == sizeof added + added.reason_len;
}
