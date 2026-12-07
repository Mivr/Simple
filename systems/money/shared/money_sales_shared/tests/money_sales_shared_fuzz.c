#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_bench.h"
#include "systems/money/shared/money_sales_shared/tests/money_sales_shared_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 8, OP_BYTES = 16, OP_MAX = 64, KIT_ONE_IN = 16 };

typedef struct step_record {
    const uint8_t *bytes;
    bool kit;
} step_record;

static money_sales_shared_sales actual_direct;
static money_sales_shared_sales preset_image;
static money_sales_shared_sales expected;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static int32_t pick_night(uint8_t selector, uint32_t raw) {
    static const int32_t edges[] = {MONEY_NIGHT_MIN - 1, MONEY_NIGHT_MIN, MONEY_NIGHT_MAX, MONEY_NIGHT_MAX + 1,
                                    INT32_MIN, INT32_MAX, 0, -1};
    uint8_t mode = selector % 6u;
    if (mode == 3u) return BENCH_FIRST_NIGHT + (int32_t)(raw % 1100u);
    if (mode == 4u) return edges[raw % 8u];
    if (mode == 5u) return (int32_t)raw;
    return BENCH_NIGHT - 2 + (int32_t)(raw % 5u);
}

static int32_t pick_cents(uint8_t selector) {
    static const int32_t cents[] = {0, 1000, 3400, 1200, 10000000, 10000001, -1, INT32_MIN, INT32_MAX, 150};
    return cents[selector % 10u];
}

static int64_t pick_total(uint8_t selector) {
    static const int64_t totals[] = {0, 5, 100000, 100000000, 100000001, -1, INT64_MIN, INT64_MAX};
    return totals[selector % 8u];
}

static int64_t pick_time(const money_sales_receipt *fact, uint8_t selector) {
    static const int64_t after[] = {0, 1, 3599, 3600, 36000, 43199, 43200, 86399, 86400, 90000, -1};
    static const int64_t special[] = {0, -1, INT64_MIN, INT64_MAX, INT64_MAX - 1};
    if (selector % 16u >= 11u) return special[selector % 5u];
    return sales_shared_bench_start(fact->night) + after[selector % 11u];
}

static money_sales_receipt receipt_of(const step_record *step) {
    static const uint32_t identifiers[] = {1, 2, 3, 4, 5, 0, UINT32_MAX, 6};
    static const uint8_t registers[] = {1, 2, 3, 1, 2, 0};
    static const uint8_t statuses[] = {2, 2, 1, 3, 2, 0, 4};
    static const uint8_t kinds[] = {1, 1, 2, 0, 3};
    const uint8_t *record = step->bytes;
    money_sales_receipt fact;
    memset(&fact, 0, sizeof fact);
    fact.receipt = identifiers[record[6] % 8u];
    fact.night = pick_night(record[1], read_u32(record + 2));
    fact.reg = registers[record[7] % 6u];
    fact.status = statuses[record[8] % 7u];
    fact.kind = kinds[record[9] % 5u];
    fact.cash_cents = pick_cents(record[10]);
    fact.card_cents = pick_cents(record[11] / 16u);
    fact.other_cents = pick_cents(record[11] % 16u == 0u ? 0 : 3);
    fact.tip_cents = pick_cents((uint8_t)(record[11] * 7u));
    fact.complete_utc = pick_time(&fact, record[12]);
    if (!step->kit && record[13] % 11u == 0u) fact.reserved[record[13] % 5u] = 1;
    return fact;
}

static void apply_fact(const step_record *step, uint16_t kind, const void *fact, uint32_t length) {
    if (step->kit) {
        require(sales_shared_bench_fold(kind, fact, length, true) == EVTEST_OK);
    } else {
        bench_direct_into(&actual_direct, kind, fact, length);
    }
}

static void run_receipt(const step_record *step) {
    money_sales_receipt fact = receipt_of(step);
    apply_fact(step, MONEY_SALES_RECEIPT_SET, &fact, sizeof fact);
    model_receipt(&fact);
}

static void run_totals(const step_record *step, uint16_t kind) {
    money_sales_night_totals fact = bench_totals_of(pick_night(step->bytes[1], read_u32(step->bytes + 2)),
                                                    pick_total(step->bytes[14]), pick_total(step->bytes[15]));
    if (!step->kit && step->bytes[13] % 13u == 0u) fact.reserved = 1;
    apply_fact(step, kind, &fact, sizeof fact);
    if (kind == MONEY_SALES_NIGHT_TOTALS_SET) model_totals_set(&fact);
    else model_totals_dropped(&fact);
}

static void run_mark(const step_record *step) {
    static const int64_t marks[] = {INT64_MIN, -1, 0, 1, INT64_MAX, 5};
    uint32_t raw = read_u32(step->bytes + 2);
    int64_t night_mark = sales_shared_bench_start(BENCH_NIGHT + (int32_t)(raw % 4u)) + (int64_t)step->bytes[7] - 1;
    money_sales_mark fact = {.up_to_utc = step->bytes[6] % 3u == 0u ? marks[raw % 6u] : night_mark};
    apply_fact(step, MONEY_SALES_TAKEN_UP_TO, &fact, sizeof fact);
    model_mark(&fact);
}

static void run_rejected(const step_record *step) {
    static const uint8_t reasons[] = {5, 1, 7, 5, 0, 255};
    money_sales_rejected fact = {.receipt = read_u32(step->bytes + 2), .night = pick_night(step->bytes[1], read_u32(step->bytes + 2)),
                                 .command = MONEY_SALES_COMMAND_RECEIPT, .reason = reasons[step->bytes[6] % 6u]};
    apply_fact(step, MONEY_SALES_REJECTED, &fact, sizeof fact);
    model_rejected(&fact);
}

static void apply(const step_record *step) {
    uint8_t kind = step->bytes[0] % 8u;
    if (kind <= 2u) run_receipt(step);
    else if (kind == 3u) run_totals(step, MONEY_SALES_NIGHT_TOTALS_SET);
    else if (kind == 4u) run_totals(step, MONEY_SALES_NIGHT_TOTALS_DROPPED);
    else if (kind == 5u) run_mark(step);
    else if (kind == 6u) run_rejected(step);
}

static void compare(const money_sales_shared_sales *actual) {
    sales_shared_model_build(&expected);
    require(memcmp(actual, &expected, sizeof expected) == 0);
}

static void start_state(const uint8_t *data, bool kit) {
    sales_shared_model_reset();
    model_preset(data[1], read_u32(data + 4), &preset_image);
    if (kit) {
        require(sales_shared_bench_open());
        require(sales_shared_bench_preset(&preset_image));
    } else {
        memcpy(&actual_direct, &preset_image, sizeof actual_direct);
    }
}

static void run_ops(const uint8_t *data, size_t size, bool kit) {
    size_t count = size < HEADER_BYTES ? 0 : (size - HEADER_BYTES) / OP_BYTES;
    if (count > OP_MAX) count = OP_MAX;
    for (size_t index = 0; index < count; index++) {
        step_record step = {.bytes = data + HEADER_BYTES + index * OP_BYTES, .kit = kit};
        apply(&step);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t header[HEADER_BYTES] = {0};
    bool kit;
    memcpy(header, data, size < HEADER_BYTES ? size : HEADER_BYTES);
    kit = header[0] % KIT_ONE_IN == 0u;
    start_state(header, kit);
    run_ops(size < HEADER_BYTES ? header : data, size < HEADER_BYTES ? HEADER_BYTES : size, kit);
    if (!kit) {
        compare(&actual_direct);
        return 0;
    }
    compare(bench_sales());
    require(sales_shared_bench_refold());
    compare(bench_sales());
    return 0;
}
