#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/books/fiscal/tests/fiscal_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, STORED_MAX = 12, INPUT_MAX = 3, KIT_ONE_IN = 8, SINK_RECORDS = 4, QUERY_SHIFT = 2 };

typedef struct fuzz_sink {
    uint32_t reserves;
    uint32_t commits;
    uint16_t kinds[SINK_RECORDS];
    uint32_t lengths[SINK_RECORDS];
    _Alignas(8) unsigned char bytes[SINK_RECORDS][FUZZ_RECORD_BYTES];
} fuzz_sink;

static fiscal_book module_book;
static fiscal_book model_book;
static fuzz_sink sink;
static model_result expected;
static uint64_t runs_seen;
static uint64_t kit_steps;

static void require(bool holds) {
    if (!holds) abort();
}

static unsigned char *sink_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    uint32_t index = sink.reserves++;
    (void)out;
    require(index < SINK_RECORDS && length <= FUZZ_RECORD_BYTES && sink.commits == index);
    sink.kinds[index] = kind;
    sink.lengths[index] = length;
    memset(sink.bytes[index], 0, FUZZ_RECORD_BYTES);
    return sink.bytes[index];
}

static void sink_commit(ev_out *out) {
    (void)out;
    sink.commits++;
}

static void module_fold(uint16_t kind, const unsigned char *bytes, uint32_t length) {
    static _Alignas(8) unsigned char copy[FUZZ_RECORD_BYTES];
    const ev_selector *selector = &fiscal_module.selectors[0];
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = bench_now_us()};
    memcpy(copy, bytes, length);
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind != kind) continue;
        require(length >= selector->folds[index].least);
        selector->folds[index].fold(&module_book, &head, copy);
    }
}

static void module_handle(const fuzz_record *input) {
    ev_view_read reads[1] = {{.state = &module_book, .bytes = sizeof module_book}};
    ev_view view = {.reads = reads, .read_count = 1, .system = BENCH_SYSTEM};
    ev_out out = {.reserve = sink_reserve, .commit = sink_commit};
    ev_head head = {.len = input->length, .kind = input->kind, .seq = 1, .time_us = bench_now_us()};
    memset(&sink, 0, sizeof sink);
    for (uint32_t index = 0; index < fiscal_module.handler_count; index++) {
        if (fiscal_module.handlers[index].kind != input->kind) continue;
        fiscal_module.handlers[index].handle(&view, &head, input->bytes, &out);
    }
}

static void require_output(uint32_t index, uint16_t kind, uint32_t length, const unsigned char *bytes) {
    require(kind == expected.kinds[index] && length == expected.lengths[index]);
    require(memcmp(bytes, expected.bytes[index], length) == 0);
}

static void deliver_direct(const fuzz_record *input) {
    module_handle(input);
    require(sink.reserves == expected.count && sink.commits == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        require_output(index, sink.kinds[index], sink.lengths[index], sink.bytes[index]);
        module_fold(sink.kinds[index], sink.bytes[index], sink.lengths[index]);
    }
}

static bool kit_reset(void) {
    static bool opened;
    static uint32_t base_used;
    static uint64_t base_seq;
    evtest_kit *kit = fiscal_bench_kit();
    if (!opened || evtest_kit_spoiled(kit)) {
        if (!fiscal_bench_open()) return false;
        base_used = kit->journal_used;
        base_seq = kit->bench.next_seq;
        opened = true;
    }
    kit->journal_used = base_used;
    kit->bench.next_seq = base_seq;
    return evtest_kit_refold(kit) == EVTEST_OK;
}

static void deliver_kit(const fuzz_record *input) {
    static bench_record record;
    kit_steps++;
    require(kit_reset() && fiscal_bench_preset(&module_book));
    require(fiscal_bench_send(input->kind, input->bytes, input->length) == EVTEST_OK);
    require(fiscal_bench_outputs() == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        require(fiscal_bench_output_at(index, &record));
        require_output(index, record.kind, record.length, record.bytes);
    }
    memcpy(&module_book, fiscal_bench_book(), sizeof module_book);
}

static void deliver(const uint8_t *seed) {
    fuzz_record input;
    fuzz_input(seed, &input);
    fiscal_model_decide(&model_book, input.kind, input.bytes, &expected);
    if (seed[FUZZ_SEED_BYTES - 1] % KIT_ONE_IN == 0 && kit_steps * KIT_ONE_IN <= runs_seen &&
        fiscal_model_in_ranges(input.kind, input.bytes)) {
        deliver_kit(&input);
    } else {
        deliver_direct(&input);
    }
    for (uint32_t index = 0; index < expected.count; index++) {
        fiscal_model_fold(&model_book, expected.kinds[index], expected.bytes[index]);
    }
}

static void fold_stored(const uint8_t *seed) {
    fuzz_record record;
    fiscal_fuzz_stored(seed, &record);
    module_fold(record.kind, record.bytes, record.length);
    fiscal_model_fold(&model_book, record.kind, record.bytes);
}

static void extreme_sales(fuzz_draw *draw) {
    money_sales_receipt sale = fiscal_bench_sale(1, fiscal_bench_day("2026-11-07"), MONEY_REG_BAR, 4000);
    money_sales_shared_sales *sales = fiscal_bench_sales();
    bench_sales_reset();
    require(bench_put_sale(&sale) && sales->n_nights == 1);
    for (size_t lane = 0; lane < MONEY_SALES_SHARED_LANES; lane++) {
        for (size_t part = 0; part < MONEY_SALES_SHARED_PARTS; part++) {
            money_sales_shared_split *split = &sales->nights[0].split[lane][part];
            split->cash_cents = fuzz_amount(draw);
            split->card_cents = fuzz_amount(draw);
            split->other_cents = fuzz_amount(draw);
            split->tip_cents = fuzz_amount(draw);
            split->refund_cents = fuzz_amount(draw);
        }
    }
}

static void query(const uint8_t *data, size_t size) {
    fuzz_draw draw;
    fiscal_month month;
    static fiscal_compare compared;
    static fiscal_register_month figures;
    static fiscal_device_check device_check;
    bool sound;
    if (size < HEADER_BYTES + FUZZ_SEED_BYTES || (data[1] >> QUERY_SHIFT) % 4u != 0) return;
    draw = fuzz_start(data + size - FUZZ_SEED_BYTES);
    extreme_sales(&draw);
    month = (fiscal_month){.month_day = fiscal_fuzz_month(&draw), .register_kind = (uint8_t)fiscal_fuzz_pick(&draw, 5)};
    sound = model_first_of_month(month.month_day) && month.register_kind >= 1 && month.register_kind <= 3;
    require(fiscal_compare_of(&module_book, fiscal_bench_sales(), &month, &compared) == sound);
    require(fiscal_register_month_of(&module_book, fiscal_bench_sales(), &month, &figures) == sound);
    if (!sound) require(fiscal_register_groups_vat(&module_book, &month) == 0);
    if (sound) (void)fiscal_register_groups_vat(&module_book, &month);
    for (uint8_t device = 1; device <= FISCAL_DEVICES_CAP; device++) {
        (void)fiscal_device_check_of(&module_book, device, month.month_day, &device_check);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / FUZZ_SEED_BYTES;
    size_t stored = size == 0 ? 0 : data[0] % (STORED_MAX + 1u);
    runs_seen++;
    memset(&module_book, 0, sizeof module_book);
    memset(&model_book, 0, sizeof model_book);
    if (size >= HEADER_BYTES) fiscal_fuzz_prelude(&module_book, data[1]);
    if (size >= HEADER_BYTES) fiscal_fuzz_prelude(&model_book, data[1]);
    if (count > stored + INPUT_MAX) count = stored + INPUT_MAX;
    for (size_t index = 0; index < count; index++) {
        const uint8_t *seed = data + HEADER_BYTES + index * FUZZ_SEED_BYTES;
        if (index < stored) fold_stored(seed);
        else deliver(seed);
        require(memcmp(&module_book, &model_book, sizeof model_book) == 0);
    }
    query(data, size);
    return 0;
}
