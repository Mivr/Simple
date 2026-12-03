#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/shared/money_bank/tests/money_bank_bench.h"

enum { BENCH_AREA_BYTES = 262144, BENCH_JOURNAL_BYTES = 4194304, BENCH_PAYLOAD_BYTES = 256, BENCH_SYSTEM = 2 };

const char money_bank_bench_iban[] = "BG92PRQX40017766554433";

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static money_bank_state bench_state;
static money_bank_state direct_state;
static evtest_kit kit;
static bool refusing;

static void refuser_on_fact(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, BANK_CARDPAY_PUT_SALE, 8);
}

static const ev_handler refuser_handlers[] = {
    {.kind = BANK_CARDPAY_SALE_SET, .least = sizeof(bank_cardpay_sale), .entry = &bank_cardpay_sale_set_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_CARDPAY_TAKEN_UP_TO, .least = sizeof(bank_cardpay_mark), .entry = &bank_cardpay_taken_up_to_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_CARDPAY_REJECTED, .least = sizeof(bank_cardpay_rejected), .entry = &bank_cardpay_rejected_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_PAYREQ_ADDED, .least = sizeof(bank_payreq_added), .entry = &bank_payreq_added_entry,
     .handle = refuser_on_fact},
    {.kind = BANK_PAYREQ_PAYMENT_MARKED, .least = sizeof(bank_payreq_payment_marked),
     .entry = &bank_payreq_payment_marked_entry, .handle = refuser_on_fact},
    {.kind = BANK_PAYREQ_CANCEL_RECORDED, .least = sizeof(bank_payreq_cancel_recorded),
     .entry = &bank_payreq_cancel_recorded_entry, .handle = refuser_on_fact},
    {.kind = BANK_PAYREQ_REJECTED, .least = sizeof(bank_payreq_rejected), .entry = &bank_payreq_rejected_entry,
     .handle = refuser_on_fact},
};

static const ev_module refuser_module = {.name = "bank.refuser", .handlers = refuser_handlers, .handler_count = 7};

static const ev_instance bench_instances[] = {{.module = &refuser_module}};

static const ev_instance bench_shared[] = {
    {.module = &money_bank_module, .state = &bench_state, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "bank", .catalog = &bank_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {BANK_CARDPAY_SALE_SET, &bank_cardpay_sale_set_entry},
    {BANK_CARDPAY_TAKEN_UP_TO, &bank_cardpay_taken_up_to_entry},
    {BANK_CARDPAY_REJECTED, &bank_cardpay_rejected_entry},
    {BANK_PAYREQ_ADDED, &bank_payreq_added_entry},
    {BANK_PAYREQ_PAYMENT_MARKED, &bank_payreq_payment_marked_entry},
    {BANK_PAYREQ_CANCEL_RECORDED, &bank_payreq_cancel_recorded_entry},
    {BANK_PAYREQ_REJECTED, &bank_payreq_rejected_entry},
};

bool money_bank_bench_open(void) {
    evtest_config config = {.system_name = "money", .subsystem = &bench_subsystem, .shared = bench_shared,
                            .shared_count = 1, .module = "bank.refuser", .area = bench_area,
                            .area_bytes = sizeof bench_area, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .inputs = bench_inputs, .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    refusing = false;
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

evtest_kit *money_bank_bench_kit(void) {
    return &kit;
}

const money_bank_bank *money_bank_bench_bank(void) {
    return evtest_state(&kit.bench, "money.bank", NULL);
}

void money_bank_bench_refusing(bool value) {
    refusing = value;
}

evtest_rc money_bank_bench_fold(uint16_t kind, const void *bytes, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = (int64_t)MONEY_BANK_BENCH_NOW_S * MONEY_BANK_MICROSECONDS,
                          .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc money_bank_bench_step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = (int64_t)MONEY_BANK_BENCH_NOW_S * MONEY_BANK_MICROSECONDS,
                          .stored = true};
    return evtest_kit_step(&kit, &event);
}

int64_t money_bank_bench_start(int32_t night) {
    return eutime_night_start_utc(night, MONEY_BANK_UTC_OFFSET_S);
}

int64_t money_bank_bench_evening(int32_t night) {
    return money_bank_bench_start(night) + MONEY_BANK_BENCH_EVENING_S;
}

void money_bank_bench_id(uint8_t sale_id[BANK_ID_BYTES], uint32_t number) {
    memset(sale_id, 0, BANK_ID_BYTES);
    memcpy(sale_id, &number, sizeof number);
    sale_id[BANK_ID_BYTES - 1u] = 0xC4;
}

bank_cardpay_sale money_bank_bench_sale_at(uint32_t number, int64_t ins_utc, int32_t amount_cents) {
    bank_cardpay_sale sale;
    memset(&sale, 0, sizeof sale);
    money_bank_bench_id(sale.sale_id, number);
    sale.ins_utc = ins_utc;
    sale.night = eutime_night(ins_utc, MONEY_BANK_UTC_OFFSET_S);
    sale.amount_cents = amount_cents;
    sale.terminal = 16001;
    sale.status = BANK_SALE_FINISHED;
    sale.type = MONEY_BANK_TYPE_CHARGE;
    sale.flags = BANK_SALE_TILL;
    return sale;
}

bank_cardpay_sale money_bank_bench_sale(uint32_t number, int32_t night, int32_t amount_cents) {
    return money_bank_bench_sale_at(number, money_bank_bench_evening(night), amount_cents);
}

evtest_rc money_bank_bench_put_sale(const bank_cardpay_sale *sale) {
    return money_bank_bench_fold(BANK_CARDPAY_SALE_SET, sale, sizeof *sale, true);
}

evtest_rc money_bank_bench_put_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return money_bank_bench_fold(BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark, true);
}

evtest_rc money_bank_bench_put_rejected(int32_t night, uint8_t reason) {
    bank_cardpay_rejected rejected = {.night = night, .command = BANK_CARDPAY_COMMAND_PUT_SALE, .reason = reason};
    money_bank_bench_id(rejected.sale, 5);
    return money_bank_bench_fold(BANK_CARDPAY_REJECTED, &rejected, sizeof rejected, true);
}

bank_payreq_added money_bank_bench_request(const money_bank_bench_given_request *given) {
    size_t length = strlen(given->reason);
    bank_payreq_added added = {.request = given->request, .requested_by = MONEY_BANK_BENCH_PERSON,
                               .amount_cents = given->amount_cents, .due_day = given->due_day,
                               .reason_len = (uint16_t)length, .iban_len = (uint8_t)strlen(money_bank_bench_iban),
                               .text_missing = length == 0 ? 1u : 0u};
    memcpy(added.iban, money_bank_bench_iban, added.iban_len);
    return added;
}

uint32_t money_bank_bench_pack_added(const money_bank_bench_given_request *given, unsigned char *out) {
    bank_payreq_added added = money_bank_bench_request(given);
    memcpy(out, &added, sizeof added);
    memcpy(out + sizeof added, given->reason, added.reason_len);
    return (uint32_t)sizeof added + added.reason_len;
}

evtest_rc money_bank_bench_put_added(const money_bank_bench_given_request *given) {
    unsigned char payload[BENCH_PAYLOAD_BYTES];
    uint32_t length = money_bank_bench_pack_added(given, payload);
    return money_bank_bench_fold(BANK_PAYREQ_ADDED, payload, length, true);
}

evtest_rc money_bank_bench_put_added_step(const money_bank_bench_given_request *given) {
    unsigned char payload[BENCH_PAYLOAD_BYTES];
    uint32_t length = money_bank_bench_pack_added(given, payload);
    return money_bank_bench_step(BANK_PAYREQ_ADDED, payload, length);
}

bank_payreq_payment_marked money_bank_bench_paid(uint32_t request, int32_t paid_day) {
    bank_payreq_payment_marked paid = {.request = request, .marked_by = MONEY_BANK_BENCH_PERSON + 1u,
                                       .paid_day = paid_day, .paid_by = BANK_PAID_BY_PERSON};
    return paid;
}

bank_payreq_cancel_recorded money_bank_bench_cancelled(uint32_t request) {
    bank_payreq_cancel_recorded cancelled = {.request = request, .cancelled_by = MONEY_BANK_BENCH_PERSON + 2u};
    return cancelled;
}

evtest_rc money_bank_bench_put_paid(uint32_t request, int32_t paid_day) {
    bank_payreq_payment_marked paid = money_bank_bench_paid(request, paid_day);
    return money_bank_bench_fold(BANK_PAYREQ_PAYMENT_MARKED, &paid, sizeof paid, true);
}

evtest_rc money_bank_bench_put_cancelled(uint32_t request) {
    bank_payreq_cancel_recorded cancelled = money_bank_bench_cancelled(request);
    return money_bank_bench_fold(BANK_PAYREQ_CANCEL_RECORDED, &cancelled, sizeof cancelled, true);
}

evtest_rc money_bank_bench_put_request_rejected(void) {
    bank_payreq_rejected rejected = {.request = 0, .command = BANK_PAYREQ_COMMAND_REQUEST,
                                     .reason = BANK_PAYREQ_REJECT_BAD_IBAN};
    return money_bank_bench_fold(BANK_PAYREQ_REJECTED, &rejected, sizeof rejected, true);
}

money_bank_bank *money_bank_bench_direct(void) {
    return &direct_state.bank;
}

void money_bank_bench_direct_reset(void) {
    memset(&direct_state, 0, sizeof direct_state);
}

static const ev_fold *direct_find(uint16_t kind) {
    const ev_selector *selector = &money_bank_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

bool money_bank_bench_direct_fold_at(uint16_t kind, const void *bytes, uint32_t length, int64_t time_us) {
    const ev_fold *fold = direct_find(kind);
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = time_us};
    if (fold == NULL || length < fold->least) return false;
    fold->fold(&direct_state, &head, bytes);
    return true;
}

bool money_bank_bench_direct_fold(uint16_t kind, const void *bytes, uint32_t length) {
    return money_bank_bench_direct_fold_at(kind, bytes, length, (int64_t)MONEY_BANK_BENCH_NOW_S * MONEY_BANK_MICROSECONDS);
}

bool money_bank_bench_direct_sale(const bank_cardpay_sale *sale) {
    return money_bank_bench_direct_fold(BANK_CARDPAY_SALE_SET, sale, sizeof *sale);
}

bool money_bank_bench_direct_mark(int64_t up_to_utc) {
    bank_cardpay_mark mark = {.up_to_utc = up_to_utc};
    return money_bank_bench_direct_fold(BANK_CARDPAY_TAKEN_UP_TO, &mark, sizeof mark);
}

bool money_bank_bench_direct_added(const money_bank_bench_given_request *given) {
    unsigned char payload[BENCH_PAYLOAD_BYTES];
    uint32_t length = money_bank_bench_pack_added(given, payload);
    return money_bank_bench_direct_fold(BANK_PAYREQ_ADDED, payload, length);
}

uint32_t money_bank_bench_direct_open(int32_t amount_cents, int32_t due_day, const char *reason) {
    money_bank_bench_given_request given = {.request = direct_state.bank.n_requests + 1u, .amount_cents = amount_cents,
                                            .due_day = due_day, .reason = reason};
    return money_bank_bench_direct_added(&given) ? direct_state.bank.n_requests : 0;
}

int32_t money_bank_bench_today(void) {
    return eutime_local_day(MONEY_BANK_BENCH_NOW_S, MONEY_BANK_UTC_OFFSET_S);
}

bool money_bank_bench_is(core_str_t value, const char *expected) {
    size_t length = strlen(expected);
    return value.len == length && (length == 0 || (value.ptr != NULL && memcmp(value.ptr, expected, length) == 0));
}
