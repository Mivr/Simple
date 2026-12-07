#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/money/books/bankbook/tests/bankbook_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, KIT_ONE_IN = 64, OP_KINDS = 8 };

static model_book model;
static bankbook_book direct_copy;
static uint64_t runs_seen;
static uint64_t kit_runs;

static void run_op(const fuzz_op *step) {
    switch (step->bytes[0] % OP_KINDS) {
    case 0:
    case 1: fuzz_account(&model, step); break;
    case 2:
    case 3: fuzz_statement(&model, step); break;
    case 4:
    case 5: bankbook_fuzz_lines(&model, step); break;
    case 6: bankbook_fuzz_month(&model, step); break;
    default: fuzz_void(&model, step); break;
    }
    fuzz_same_counts(&model);
}

static size_t op_bytes(const uint8_t *bytes, size_t left) {
    static const uint8_t lengths[OP_KINDS] = {9, 9, 10, 10, 3, 3, 3, 4};
    uint8_t kind = bytes[0] % OP_KINDS;
    size_t length = lengths[kind];
    if ((kind == 4u || kind == 5u) && left > 2u) length += (size_t)(bytes[2] % MODEL_BATCH + 1u) * 3u;
    return length < left ? length : left;
}

static void run_all(const uint8_t *data, size_t size) {
    size_t offset = HEADER_BYTES;
    bankbook_model_reset(&model);
    bankbook_fuzz_stored(&model, data[0]);
    fuzz_same_counts(&model);
    for (uint32_t done = 0; done < FUZZ_OPS_MAX && offset < size; done++) {
        fuzz_op step = {.bytes = data + offset, .count = op_bytes(data + offset, size - offset)};
        run_op(&step);
        offset += step.count;
    }
}

static bool through_kit(const uint8_t *data) {
    return data[1] % KIT_ONE_IN == 0u && kit_runs * KIT_ONE_IN <= runs_seen;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    runs_seen++;
    if (size < HEADER_BYTES) return 0;
    bankbook_fuzz_require(bankbook_bench_open_direct());
    run_all(data, size);
    if (!through_kit(data)) return 0;
    kit_runs++;
    memcpy(&direct_copy, bench_book(), sizeof direct_copy);
    bankbook_fuzz_require(bankbook_bench_open());
    run_all(data, size);
    bankbook_fuzz_require(memcmp(&direct_copy, bench_book(), sizeof direct_copy) == 0);
    return 0;
}
