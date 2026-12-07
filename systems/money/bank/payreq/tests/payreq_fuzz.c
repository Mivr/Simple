#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/bank/payreq/tests/payreq_fuzz_input.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PATHS = 8, KIT_PATH = 7, DELIVERIES = 5, FOLDS = 5, TITLE_BYTES = 32, PACKED_BYTES = 512 };

static const uint16_t raise_slot = EV_SCOPE_SLOT * EV_SCOPE_KINDS;
static bool direct_built;
static fuzz_ask ask;
static payreq_raises model_raises;
static payreq_reasons model_reasons;
static _Alignas(8) unsigned char packed[PACKED_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static model_world world_now(void) {
    return (model_world){payreq_direct_bank(), payreq_direct_invoices(), direct_ledger(), payreq_direct_sales(), &direct_payreq()->raises,
                         payreq_direct_instance()->view.system};
}

static const unsigned char *output_of(uint16_t kind, uint32_t nth, uint32_t *len) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(payreq_direct_output(kind, nth, &head, &payload));
    *len = head.len;
    return payload;
}

static void check_refused(const model_answer *expected) {
    static bank_answered_requests answered;
    bank_payreq_rejected rejected;
    uint32_t len = 0;
    require(payreq_direct_total() == 2 && payreq_direct_count(BANK_PAYREQ_REJECTED) == 1 && direct_answered(&answered));
    memcpy(&rejected, output_of(BANK_PAYREQ_REJECTED, 0, &len), sizeof rejected);
    require(rejected.reason == expected->reason && answered.outcome == BANK_OUTCOME_REFUSED);
    require(answered.module_reason == expected->reason && answered.refusal == 0);
}

static void check_links(const model_answer *expected, const bank_answered_requests *answered) {
    uint32_t len = 0;
    for (uint32_t index = 0; index < expected->sent; index++) {
        invoices_set_payment payment;
        memcpy(&payment, output_of(INVOICES_SET_PAYMENT, index, &len), sizeof payment);
        require(len == sizeof payment && payment.invoice == expected->sent_ids[index]);
        require(payment.reference == expected->request && payment.paid_by == INVOICES_PAID_BY_REQUEST);
    }
    for (uint32_t index = 0; index < ask.request.invoice_count; index++) {
        require(answered->link_reasons[index] == expected->links[index]);
    }
}

static void check_added(const model_answer *expected) {
    static bank_answered_requests answered;
    bank_payreq_added added;
    uint32_t len = 0;
    const unsigned char *payload;
    require(payreq_direct_total() == 2u + expected->sent && payreq_direct_count(BANK_PAYREQ_ADDED) == 1);
    require(payreq_direct_count(INVOICES_SET_PAYMENT) == expected->sent && direct_answered(&answered));
    payload = output_of(BANK_PAYREQ_ADDED, 0, &len);
    memcpy(&added, payload, sizeof added);
    require(added.request == expected->request && added.amount_cents == ask.request.amount_cents);
    require(len == sizeof added + ask.tail_bytes && memcmp(payload + sizeof added, ask.text, ask.tail_bytes) == 0);
    require(answered.outcome == BANK_OUTCOME_DONE && answered.request == expected->request);
    check_links(expected, &answered);
}

static void deliver_request(fuzz_reader *input, int64_t time_us) {
    model_world world = world_now();
    model_ask asked = {.request = &ask.request, .tail_bytes = 0, .time_us = time_us};
    static model_answer expected;
    uint32_t bytes;
    fuzz_make_ask(input, time_us, &ask);
    asked.tail_bytes = ask.tail_bytes;
    expected = payreq_model_request(&world, &asked);
    bytes = (uint32_t)sizeof ask.request + ask.tail_bytes;
    memcpy(packed, &ask.request, sizeof ask.request);
    memcpy(packed + sizeof ask.request, ask.text, ask.tail_bytes);
    require(payreq_direct_handle(BANK_PAYREQ_REQUEST, packed, bytes, time_us) && payreq_direct_sound());
    if (expected.outcome == 0) require(payreq_direct_total() == 0);
    if (expected.outcome == BANK_OUTCOME_REFUSED) check_refused(&expected);
    if (expected.outcome == BANK_OUTCOME_DONE) check_added(&expected);
}

static void check_closed(const model_answer *expected, uint16_t fact) {
    static bank_answered_requests answered;
    require(payreq_direct_sound());
    if (expected->outcome == 0) require(payreq_direct_total() == 0);
    if (expected->outcome == BANK_OUTCOME_REFUSED) {
        check_refused(expected);
        return;
    }
    if (expected->outcome == 0) return;
    require(payreq_direct_total() == 2 && payreq_direct_count(fact) == 1 && direct_answered(&answered));
    require(answered.outcome == BANK_OUTCOME_DONE && answered.request == expected->request);
}

static void deliver_close(fuzz_reader *input, int64_t time_us, bool marking) {
    model_world world = world_now();
    bank_payreq_mark_paid paid = fuzz_mark(input, time_us);
    bank_payreq_cancel cancel = fuzz_cancel(input);
    static model_answer expected;
    if (marking) {
        expected = payreq_model_mark(&world, &paid, time_us);
        require(payreq_direct_handle(BANK_PAYREQ_MARK_PAID, &paid, sizeof paid, time_us));
        check_closed(&expected, BANK_PAYREQ_PAYMENT_MARKED);
        return;
    }
    expected = model_cancel(&world, &cancel, time_us);
    require(payreq_direct_handle(BANK_PAYREQ_CANCEL, &cancel, sizeof cancel, time_us));
    check_closed(&expected, BANK_PAYREQ_CANCEL_RECORDED);
}

static void deliver_tick(int64_t time_us) {
    model_world world = world_now();
    model_raise expected = payreq_model_tick(&world, time_us);
    clock_tick tick = {.missed = 0, .reserved = 0};
    notify_raise raise;
    uint32_t len = 0;
    const unsigned char *payload;
    uint32_t subject = 0;
    require(payreq_direct_handle(BANK_CLOCK_TICK, &tick, sizeof tick, time_us) && payreq_direct_sound());
    require(payreq_direct_total() == (expected.raised ? 1u : 0u));
    if (!expected.raised) return;
    payload = output_of(raise_slot, 0, &len);
    memcpy(&raise, payload, sizeof raise);
    memcpy(&subject, raise.subject, sizeof subject);
    require(raise.kind == expected.kind && subject == expected.subject && raise.night == expected.night);
    require(raise.amount_cents == expected.amount_cents && raise.title_bytes == expected.title_bytes);
    require(len == sizeof raise + raise.title_bytes);
    require(memcmp(payload + sizeof raise, expected.title, expected.title_bytes) == 0);
}

static void deliver_refusal(fuzz_reader *input) {
    model_world world = world_now();
    ev_step_refused refusal = {.at_seq = 9, .origin_seq = payreq_fuzz_byte(input) % 6u, .kind = 9, .emit_kind = 9};
    model_raise expected;
    bank_raise_refused refused;
    uint32_t len = 0;
    uint32_t subject = 0;
    refusal.origin_system = payreq_fuzz_byte(input) % 4u == 3u ? 5u : world.system;
    if (payreq_fuzz_byte(input) % 4u == 3u) refusal.origin_seq = (uint64_t)fuzz_i64(input);
    expected = payreq_model_refusal(&world, &refusal);
    require(payreq_direct_handle(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, bench_us(BENCH_NOW_S)) && payreq_direct_sound());
    require(payreq_direct_total() == (expected.raised ? 1u : 0u));
    if (!expected.raised) return;
    memcpy(&refused, output_of(BANK_RAISE_REFUSED, 0, &len), sizeof refused);
    memcpy(&subject, refused.subject, sizeof subject);
    require(refused.kind == expected.kind && subject == expected.subject);
}

static void direct_path(fuzz_reader *input) {
    evwire_report report;
    int64_t time_us;
    uint32_t stored = payreq_fuzz_byte(input) % (FUZZ_STORED_MAX + 1u);
    if (!direct_built) require(direct_open(&report) == EVPLAN_OK);
    direct_built = true;
    payreq_direct_reset();
    time_us = payreq_fuzz_time_us(input);
    for (uint32_t record = 0; record < stored; record++) payreq_fuzz_place(input, time_us);
    switch (payreq_fuzz_byte(input) % DELIVERIES) {
    case 0: deliver_request(input, time_us); break;
    case 1: deliver_close(input, time_us, true); break;
    case 2: deliver_close(input, time_us, false); break;
    case 3: deliver_tick(time_us); break;
    default: deliver_refusal(input); break;
    }
}

static uint32_t pack_notify(fuzz_reader *input, uint16_t kind, uint8_t subject[BANK_SUBJECT_BYTES]) {
    notify_raise raise = {.kind = kind, .night = (int32_t)fuzz_u32(input), .amount_cents = fuzz_i64(input)};
    raise.title_bytes = (uint16_t)(payreq_fuzz_byte(input) % (TITLE_BYTES + 2u));
    memcpy(raise.subject, subject, BANK_SUBJECT_BYTES);
    memcpy(packed, &raise, sizeof raise);
    memset(packed + sizeof raise, 'T', raise.title_bytes);
    return (uint32_t)sizeof raise + raise.title_bytes;
}

static evtest_rc fold_notify(fuzz_reader *input, uint16_t kind, uint8_t *subject, bool stored) {
    uint8_t choice = payreq_fuzz_byte(input) % 3u;
    uint16_t into = choice == 0u ? MONEY_FOREIGN_NOTIFY_RAISE : MONEY_FOREIGN_NOTIFY_OPENED;
    notify_rejected rejected = {.notification = fuzz_u32(input), .kind = kind, .reason = payreq_fuzz_byte(input)};
    uint64_t seq = evtest_next_seq(&payreq_bench_kit()->bench);
    evtest_rc result;
    memcpy(rejected.subject, subject, BANK_SUBJECT_BYTES);
    if (choice == 2u) {
        result = payreq_bench_fold(MONEY_FOREIGN_NOTIFY_REJECTED, &rejected, sizeof rejected, stored);
        if (result == EVTEST_OK) payreq_model_fold_release(&model_raises, kind, subject);
        return result;
    }
    result = payreq_bench_fold(into, packed, pack_notify(input, kind, subject), stored);
    if (result == EVTEST_OK && choice == 0u) payreq_model_fold_raise(&model_raises, kind, subject, seq);
    if (result == EVTEST_OK && choice == 1u) payreq_model_fold_opened(&model_raises, kind, subject);
    return result;
}

static evtest_rc fold_refused(fuzz_reader *input, uint16_t kind, const uint8_t *subject, bool stored) {
    bank_raise_refused refused;
    evtest_rc result;
    memset(&refused, 0, sizeof refused);
    refused.kind = kind;
    memcpy(refused.subject, subject, BANK_SUBJECT_BYTES);
    if (payreq_fuzz_byte(input) % 8u == 0u) refused.reserved[0] = 1;
    result = payreq_bench_fold(BANK_RAISE_REFUSED, &refused, sizeof refused, stored);
    if (result == EVTEST_OK) payreq_model_fold_release(&model_raises, kind, subject);
    return result;
}

static evtest_rc fold_reason(fuzz_reader *input, bool stored) {
    bank_payreq_reason_set reason = {.request = fuzz_request_id(input)};
    char text[FUZZ_TEXT_MAX];
    uint32_t bytes = fuzz_text(input, text);
    evtest_rc result;
    reason.text_bytes = (uint16_t)bytes;
    if (payreq_fuzz_byte(input) % 8u == 0u) reason.reserved = 1;
    bytes = bytes < FUZZ_TEXT_MAX ? bytes : FUZZ_TEXT_MAX;
    memcpy(packed, &reason, sizeof reason);
    memcpy(packed + sizeof reason, text, bytes);
    result = payreq_bench_fold(BANK_PAYREQ_REASON_SET, packed, (uint32_t)sizeof reason + bytes, stored);
    if (result == EVTEST_OK) model_fold_reason(&model_reasons, &reason, text, bytes);
    return result;
}

static void kit_fold_one(fuzz_reader *input, bool stored) {
    uint16_t kind = fuzz_notify_kind(input);
    uint8_t subject[BANK_SUBJECT_BYTES];
    uint8_t choice = payreq_fuzz_byte(input) % 3u;
    evtest_rc result = EVTEST_OK;
    payreq_fuzz_subject(input, kind, subject);
    if (choice == 0u) result = fold_notify(input, kind, subject, stored);
    if (choice == 1u) result = fold_refused(input, kind, subject, stored);
    if (choice == 2u) result = fold_reason(input, stored);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
}

static void preset_pool(fuzz_reader *input) {
    static const uint32_t pools[] = {0, PAYREQ_REASON_POOL_BYTES - 30u, PAYREQ_REASON_POOL_BYTES, UINT32_MAX};
    model_reasons.used = pools[payreq_fuzz_byte(input) % 4u];
    if (model_reasons.used == 0) return;
    require(evtest_kit_preset(payreq_bench_kit(), "bank.payreq_reasons", &model_reasons, sizeof model_reasons) == EVTEST_OK);
}

static void kit_path(fuzz_reader *input) {
    uint32_t stored = payreq_fuzz_byte(input) % (FUZZ_STORED_MAX + 1u);
    require(payreq_bench_open());
    memset(&model_raises, 0, sizeof model_raises);
    memset(&model_reasons, 0, sizeof model_reasons);
    preset_pool(input);
    for (uint32_t record = 0; record < stored; record++) kit_fold_one(input, true);
    kit_fold_one(input, payreq_fuzz_byte(input) % 2u == 0u);
    require(memcmp(&model_raises, payreq_bench_raises(), sizeof model_raises) == 0);
    require(memcmp(&model_reasons, bench_reasons(), sizeof model_reasons) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader input = {.data = data, .size = size, .place = 0};
    if (payreq_fuzz_byte(&input) % PATHS == KIT_PATH) {
        kit_path(&input);
        return 0;
    }
    direct_path(&input);
    return 0;
}
