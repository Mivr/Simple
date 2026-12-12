#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/invoices/watch/tests/watch_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { PATHS = 8, KIT_PATH = 7, PACKED_BYTES = 128, TITLE_MAX = 32, FOLD_KINDS = 4 };

static bool direct_built;
static watch_raises model_raises;
static _Alignas(8) unsigned char packed[PACKED_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static model_world world_now(void) {
    return (model_world){watch_direct_invoices(), watch_direct_bank(), watch_direct_ledger(), &direct_watch()->raises,
                         watch_direct_instance()->view.system};
}

static uint32_t pack_notify(fuzz_reader *input, uint16_t kind, const uint8_t *subject) {
    notify_raise raise = {.kind = kind, .night = (int32_t)watch_fuzz_u32(input), .amount_cents = watch_fuzz_i64(input)};
    raise.title_bytes = (uint16_t)(watch_fuzz_byte(input) % (TITLE_MAX + 2u));
    memcpy(raise.subject, subject, INVOICES_SUBJECT_BYTES);
    memcpy(packed, &raise, sizeof raise);
    memset(packed + sizeof raise, 'T', raise.title_bytes);
    return (uint32_t)sizeof raise + raise.title_bytes;
}

static uint32_t pack_rejected(fuzz_reader *input, uint16_t kind, const uint8_t *subject) {
    notify_rejected rejected = {.notification = watch_fuzz_u32(input), .kind = kind, .reason = watch_fuzz_byte(input)};
    memcpy(rejected.subject, subject, INVOICES_SUBJECT_BYTES);
    memcpy(packed, &rejected, sizeof rejected);
    return sizeof rejected;
}

static uint32_t pack_refused(fuzz_reader *input, uint16_t kind, const uint8_t *subject) {
    invoices_raise_refused refused;
    memset(&refused, 0, sizeof refused);
    refused.kind = kind;
    memcpy(refused.subject, subject, INVOICES_SUBJECT_BYTES);
    if (watch_fuzz_byte(input) % 8u == 0u) refused.reserved[0] = 1;
    memcpy(packed, &refused, sizeof refused);
    return sizeof refused;
}

static uint32_t pack_fold(fuzz_reader *input, uint32_t choice, uint16_t kind, const uint8_t *subject) {
    if (choice < 2u) return pack_notify(input, kind, subject);
    if (choice == 2u) return pack_rejected(input, kind, subject);
    return pack_refused(input, kind, subject);
}

static void model_fold(uint32_t choice, uint16_t kind, const uint8_t *subject, uint64_t seq) {
    if (choice == 0u) model_fold_raise(&model_raises, kind, subject, seq);
    if (choice == 1u) model_fold_opened(&model_raises, kind, subject);
    if (choice > 1u) model_fold_release(&model_raises, kind, subject);
}

static void direct_fold_one(fuzz_reader *input) {
    static const uint16_t kinds[FOLD_KINDS] = {DIRECT_RAISE, DIRECT_RAISE + 1u, DIRECT_RAISE + 2u,
                                               INVOICES_RAISE_REFUSED};
    uint32_t choice = watch_fuzz_byte(input) % FOLD_KINDS;
    uint16_t kind = fuzz_kind(input);
    uint8_t subject[INVOICES_SUBJECT_BYTES];
    ev_head head = {.kind = kinds[choice], .seq = watch_fuzz_seq(input), .time_us = watch_fuzz_time_us(input)};
    const ev_fold *row = &watch_module.selectors[0].folds[choice];
    watch_fuzz_subject(input, subject);
    head.len = pack_fold(input, choice, kind, subject);
    require(row->kind == head.kind);
    memcpy(&model_raises, &direct_watch()->raises, sizeof model_raises);
    model_fold(choice, kind, subject, head.seq);
    row->fold(&direct_watch()->raises, &head, packed);
    require(memcmp(&model_raises, &direct_watch()->raises, sizeof model_raises) == 0);
}

static const unsigned char *output_of(uint16_t kind, uint32_t *len) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(watch_direct_output(kind, 0, &head, &payload));
    *len = head.len;
    return payload;
}

static uint32_t outputs_but_wake(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t total = watch_direct_total();
    require(!watch_direct_output(INVOICES_CLOCK_WAKE, 1, &head, &payload));
    return watch_direct_output(INVOICES_CLOCK_WAKE, 0, &head, &payload) ? total - 1u : total;
}

static void check_subject(const uint8_t *subject, uint32_t invoice) {
    uint8_t expected[INVOICES_SUBJECT_BYTES] = {0};
    memcpy(expected, &invoice, sizeof invoice);
    require(memcmp(subject, expected, sizeof expected) == 0);
}

static void deliver_tick(int64_t time_us) {
    model_world world = world_now();
    model_raise expected = watch_model_tick(&world, time_us);
    notify_raise raise;
    uint32_t len = 0;
    const unsigned char *payload;
    require(watch_direct_tick(time_us) && watch_direct_sound());
    require(outputs_but_wake() == (expected.raised ? 1u : 0u));
    if (!expected.raised) return;
    payload = output_of(DIRECT_RAISE, &len);
    memcpy(&raise, payload, sizeof raise);
    check_subject(raise.subject, expected.invoice);
    require(raise.kind == INVOICES_NOTIFY_UNPAID && raise.night == 0 && raise.amount_cents == expected.amount_cents);
    require(raise.title_bytes == expected.title_bytes && len == sizeof raise + raise.title_bytes);
    require(memcmp(payload + sizeof raise, expected.title, expected.title_bytes) == 0);
}

static void deliver_refusal(fuzz_reader *input) {
    model_world world = world_now();
    ev_step_refused refusal = {.at_seq = 9, .origin_seq = watch_fuzz_seq(input), .kind = 9, .emit_kind = 9};
    model_raise expected;
    invoices_raise_refused refused;
    uint32_t len = 0;
    refusal.origin_system = watch_fuzz_byte(input) % 4u == 3u ? 5u : world.system;
    expected = watch_model_refusal(&world, &refusal);
    require(watch_direct_handle(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal, watch_fuzz_time_us(input)) && watch_direct_sound());
    require(outputs_but_wake() == (expected.raised ? 1u : 0u));
    if (!expected.raised) return;
    memcpy(&refused, output_of(INVOICES_RAISE_REFUSED, &len), sizeof refused);
    require(len == sizeof refused && refused.kind == INVOICES_NOTIFY_UNPAID);
    check_subject(refused.subject, expected.invoice);
}

static void direct_path(fuzz_reader *input) {
    evwire_report report;
    int64_t time_us;
    uint32_t stored = watch_fuzz_byte(input) % (FUZZ_STORED_MAX + 1u);
    if (!direct_built) require(watch_direct_open(&report) == EVPLAN_OK);
    direct_built = true;
    watch_direct_reset();
    time_us = watch_fuzz_time_us(input);
    for (uint32_t record = 0; record < stored; record++) {
        if (watch_fuzz_byte(input) % 3u == 0u) {
            direct_fold_one(input);
        } else {
            fuzz_place(input, time_us);
        }
    }
    if (watch_fuzz_byte(input) % 4u == 3u) {
        deliver_refusal(input);
        return;
    }
    deliver_tick(time_us);
}

static void kit_fold_one(fuzz_reader *input, bool stored) {
    static const uint16_t kinds[FOLD_KINDS] = {MONEY_FOREIGN_NOTIFY_RAISE, MONEY_FOREIGN_NOTIFY_OPENED,
                                               MONEY_FOREIGN_NOTIFY_REJECTED, INVOICES_RAISE_REFUSED};
    uint32_t choice = watch_fuzz_byte(input) % FOLD_KINDS;
    uint16_t kind = fuzz_kind(input);
    uint8_t subject[INVOICES_SUBJECT_BYTES];
    uint64_t seq = evtest_next_seq(&bench_kit()->bench);
    uint32_t bytes;
    evtest_rc result;
    watch_fuzz_subject(input, subject);
    bytes = pack_fold(input, choice, kind, subject);
    result = watch_bench_fold(kinds[choice], packed, bytes, stored);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) model_fold(choice, kind, subject, seq);
}

static void kit_path(fuzz_reader *input) {
    uint32_t stored = watch_fuzz_byte(input) % (FUZZ_STORED_MAX + 1u);
    require(watch_bench_open());
    memset(&model_raises, 0, sizeof model_raises);
    for (uint32_t record = 0; record < stored; record++) kit_fold_one(input, true);
    kit_fold_one(input, watch_fuzz_byte(input) % 2u == 0u);
    require(memcmp(&model_raises, watch_bench_raises(), sizeof model_raises) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader input = {.data = data, .size = size, .place = 0};
    if (watch_fuzz_byte(&input) % PATHS == KIT_PATH) {
        kit_path(&input);
        return 0;
    }
    direct_path(&input);
    return 0;
}
