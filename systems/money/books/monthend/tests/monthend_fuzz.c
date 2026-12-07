#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/money/books/monthend/src/monthend_glue.h"
#include "systems/money/books/monthend/tests/monthend_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, KIT_ONE_IN = 16 };

static const uint32_t hash_start = 2166136261u;
static const uint32_t hash_factor = 16777619u;

static monthend_months live;
static monthend_months model;
static direct_sink sink;
static model_output expected;
static bool kit_run;

static uint32_t hash_of(const uint8_t *data, size_t size) {
    uint32_t hash = hash_start;
    for (size_t index = 0; index < size; index++) hash = (hash ^ data[index]) * hash_factor;
    return hash;
}

static evtest_event event_of(const fuzz_record *record) {
    evtest_event event = {.kind = record->kind, .len = record->length, .payload = &record->body,
                          .time_us = record->time_us, .stored = true};
    return event;
}

static void fold_live(const fuzz_record *record) {
    ev_head head = {.len = record->length, .kind = record->kind, .seq = 1, .time_us = record->time_us};
    if (record->kind == BOOKS_MONTHEND_MARKED) monthend_months_on_marked(&live, &head, &record->body.marked);
    if (record->kind == BOOKS_MONTHEND_CLOSED) monthend_months_on_closed(&live, &head, &record->body.closed);
    if (record->kind == BOOKS_MONTHEND_REOPENED) monthend_months_on_reopened(&live, &head, &record->body.reopened);
    if (record->kind == BOOKS_MONTHEND_CLASS_SET) monthend_months_on_class_set(&live, &head, &record->body.class_set);
    if (record->kind == BOOKS_MONTHEND_REJECTED) monthend_months_on_rejected(&live, &head, &record->body.rejected);
}

static void fold_direct(const fuzz_record *record) {
    model_input input = {.kind = record->kind, .payload = &record->body, .time_us = record->time_us};
    fold_live(record);
    monthend_model_fold(&model, &input);
}

static void fold_both(const fuzz_record *record) {
    evtest_event event = event_of(record);
    evtest_rc result;
    if (kit_run) {
        result = evtest_kit_fold(monthend_bench_kit(), &event);
        monthend_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
        if (result == EVTEST_INVALID) return;
    }
    fold_direct(record);
}

static void check_close(const fuzz_record *record) {
    ev_head head = {.len = record->length, .kind = record->kind, .seq = 1, .time_us = record->time_us};
    int64_t seconds = monthend_seconds(&head);
    uint8_t decision = monthend_close_check(&live, &record->body.closed, seconds);
    fuzz_record fact = *record;
    monthend_fuzz_require(decision == model_close_decision(&model, &record->body.closed, model_seconds(record->time_us)));
    if (decision != MONTHEND_EMIT) {
        fact.kind = BOOKS_MONTHEND_REJECTED;
        fact.length = sizeof fact.body.rejected;
        fact.body.rejected = monthend_rejected_of(BOOKS_REQUEST_MONTHEND_CLOSE, record->body.closed.month_day, decision, 0);
    }
    fold_both(&fact);
}

static bool same_record(uint16_t kind, uint32_t length, const unsigned char *bytes, const model_record *record) {
    return kind == record->kind && length == record->length && memcmp(bytes, record->bytes, length) == 0;
}

static void compare_sink(void) {
    monthend_fuzz_require(sink.reserves == sink.commits && sink.commits == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        monthend_fuzz_require(same_record(sink.kinds[index], sink.lengths[index], sink.bytes[index], &expected.record[index]));
    }
}

static void compare_kit(void) {
    monthend_fuzz_require(monthend_bench_count() == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        uint32_t length = 0;
        const unsigned char *payload = monthend_bench_payload(index, &length);
        monthend_fuzz_require(payload != NULL && same_record(monthend_bench_kind(index), length, payload, &expected.record[index]));
    }
    monthend_fuzz_require(evtest_kit_fold_outputs(monthend_bench_kit()) == EVTEST_OK);
}

static void fold_expected(int64_t time_us) {
    for (uint32_t index = 0; index < expected.count; index++) {
        const model_record *output = &expected.record[index];
        fuzz_record fact = {.kind = output->kind, .length = output->length, .time_us = time_us};
        if (output->kind == BOOKS_ANSWERED_STATUS || output->kind == BOOKS_ANSWERED_PNL) continue;
        monthend_fuzz_require(output->length <= sizeof fact.body);
        memcpy(&fact.body, output->bytes, output->length);
        fold_direct(&fact);
    }
}

static void deliver(const fuzz_record *record) {
    bench_request request = {.kind = record->kind, .length = record->length, .payload = &record->body};
    model_input input = {.kind = record->kind, .payload = &record->body, .time_us = record->time_us};
    evtest_event event = event_of(record);
    evtest_rc result = EVTEST_OK;
    if (kit_run) result = evtest_kit_deliver(monthend_bench_kit(), &event);
    monthend_fuzz_require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_INVALID) return;
    model_request(&model, &input, &expected);
    monthend_bench_direct(&request, &live, record->time_us, &sink);
    compare_sink();
    if (kit_run) compare_kit();
    fold_expected(record->time_us);
}

static void step(const uint8_t *seed, bool stored) {
    static fuzz_record record;
    if (stored) {
        monthend_fuzz_read_stored(seed, &record);
        fold_both(&record);
    } else {
        fuzz_read_request(seed, &record);
        if (record.close_check) check_close(&record);
        else deliver(&record);
    }
}

static void compare_reads(void) {
    static int32_t closed[MONTHEND_MONTHS_CAP];
    uint32_t count = monthend_closed_months(&live, closed, MONTHEND_MONTHS_CAP);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < model_months_used(&model); index++) {
        if (model.months[index].state != MONTHEND_STATE_CLOSED) continue;
        monthend_fuzz_require(seen < count && closed[seen] == model.months[index].month_day);
        seen++;
    }
    monthend_fuzz_require(seen == count);
    for (uint32_t index = 0; index < FUZZ_POOL_MONTHS; index++) {
        int32_t day = fuzz_pool_month(index);
        bool held = eutime_month_first(day) != 0 && model_closed(&model, eutime_month_first(day));
        monthend_fuzz_require(monthend_month_closed(&live, day) == held);
    }
    monthend_fuzz_require(memcmp(&live, &model, sizeof live) == 0);
    if (kit_run) monthend_fuzz_require(memcmp(bench_months(), &live, sizeof live) == 0);
}

static bool kit_reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = monthend_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (!monthend_bench_open()) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    return monthend_bench_preset(&live);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static bool ready;
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (FUZZ_STORED_MAX + 1u);
    if (!ready) fuzz_pools();
    ready = true;
    monthend_fuzz_preset(size < HEADER_BYTES ? 0 : data[1], &live);
    memcpy(&model, &live, sizeof model);
    kit_run = hash_of(data, size) % KIT_ONE_IN == 0u;
    if (kit_run) monthend_fuzz_require(kit_reset());
    if (count > stored + FUZZ_REQUESTS_MAX) count = stored + FUZZ_REQUESTS_MAX;
    for (size_t index = 0; index < count; index++) step(data + HEADER_BYTES + index * FUZZ_SEED_BYTES, index < stored);
    compare_reads();
    return 0;
}
