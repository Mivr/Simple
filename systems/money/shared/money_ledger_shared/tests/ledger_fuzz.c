#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/money/shared/money_ledger_shared/tests/ledger_bench.h"
#include "systems/money/shared/money_ledger_shared/tests/ledger_model_check.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEAD_BYTES = 8, OP_BYTES = 20, OP_MAX = 48, KIT_EVERY = 16, BASE_NIGHT = 20000 };

typedef struct operation {
    const uint8_t *bytes;
    bool kit;
} operation;

typedef struct message {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    uint32_t tail_length;
} message;

static model expected;
static money_ledger_shared_ledger direct_state;
static uint8_t tail_bytes[2048];
static int64_t current_time;

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t read_u32(const uint8_t *bytes) {
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return value;
}

static int32_t pick_night(uint8_t mode, uint32_t raw) {
    static const int32_t edges[] = {MODEL_NIGHT_FIRST - 1, MODEL_NIGHT_FIRST, MODEL_NIGHT_LAST, MODEL_NIGHT_LAST + 1, INT32_MIN, INT32_MAX, 0, -1};
    if (mode % 6u == 1u) return edges[raw % 8u];
    if (mode % 6u == 2u) return (int32_t)raw;
    return BASE_NIGHT + (int32_t)(raw % 4u);
}

static int32_t pick_cents(uint8_t mode, uint32_t raw, int32_t limit) {
    const int32_t edges[] = {0, 1, 5000, limit, limit + 1, -1, INT32_MIN, INT32_MAX};
    if (mode % 4u == 0u) return (int32_t)(raw % 100000u);
    return edges[raw % 8u];
}

static int64_t pick_time(uint8_t mode, uint32_t raw) {
    const int64_t edges[] = {INT64_MIN, 0, 999999, 1000000, 7000000, INT64_MAX, -1, INT64_MIN + 1};
    return mode % 3u == 0u ? (int64_t)raw * 1000 : edges[raw % 8u];
}

static uint32_t pick_length(uint8_t mode) {
    static const uint32_t lengths[] = {0, 1, 5, 31, 32, 33, 100, 768, 769, 800, 52, 53};
    return lengths[mode % 12u];
}

static uint32_t pick_number(uint8_t mode, uint32_t next, uint32_t raw) {
    if (mode % 8u < 5u) return next;
    if (mode % 8u == 5u) return next > 1u ? next - 1u : 0;
    return mode % 8u == 6u ? next + raw % 3u : raw;
}

static const uint8_t *fill_tail(uint32_t length, uint8_t seed) {
    for (uint32_t index = 0; index < length && index < sizeof tail_bytes; index++) tail_bytes[index] = (uint8_t)('a' + (seed + index) % 26u);
    return tail_bytes;
}

static void deliver_kit(const message *held) {
    ledger_scene_fact *fact = ledger_scene_bare_fact(held->kind, held->fixed, held->fixed_bytes);
    evtest_rc result;
    if (held->tail_length > 0) ledger_scene_set_tail(fact, tail_bytes, held->tail_length);
    ledger_bench_time(current_time);
    result = ledger_bench_fold(fact, true);
    require(result == EVTEST_OK || result == EVTEST_INVALID);
    if (result == EVTEST_OK) require(model_fact(&expected, held->kind, &(model_input){current_time, fact->bytes, fact->length}));
}

static void deliver_direct(const message *held) {
    ledger_scene_fact *fact = ledger_scene_bare_fact(held->kind, held->fixed, held->fixed_bytes);
    if (held->tail_length > 0) ledger_scene_set_tail(fact, tail_bytes, held->tail_length);
    ledger_scene_deliver(&direct_state, current_time, fact);
    require(model_fact(&expected, held->kind, &(model_input){current_time, fact->bytes, fact->length}));
}

static void send(const operation *step, const message *held) {
    if (step->kit) deliver_kit(held);
    else deliver_direct(held);
}

static void entry_operation(const operation *step) {
    static const uint8_t shapes[][4] = {{1, 1, 1, 0}, {1, 1, 1, 3}, {2, 2, 2, 0}, {2, 3, 1, 0}, {1, 4, 8, 0}, {2, 4, 7, 0},
                                        {1, 5, 10, 0}, {2, 5, 10, 0}, {1, 6, 1, 0}, {2, 2, 6, 0}, {1, 1, 1, 1}, {1, 4, 9, 0}};
    const uint8_t *raw = step->bytes;
    const uint8_t *shape = shapes[raw[3] % 12u];
    uint32_t first = pick_length(raw[10]);
    uint32_t second = pick_length(raw[11]);
    money_ledger_entry_added fixed = {.entry = pick_number(raw[1], expected.n_entries + 1u, read_u32(raw + 12)),
                                      .night = pick_night(raw[2], read_u32(raw + 4)), .amount_cents = pick_cents(raw[4], read_u32(raw + 8), 2000000),
                                      .recorded_by = raw[5], .import_key = raw[6] % 4u, .replaces = raw[7] % (expected.n_voids + 2u),
                                      .direction = shape[0], .kind = shape[1], .category = shape[2], .till = shape[3],
                                      .counterparty_bytes = (uint16_t)first, .note_bytes = (uint16_t)second,
                                      .flags = raw[8] % 8u == 0u ? (uint8_t)(raw[9] & 31u) : (uint8_t)(raw[9] & 14u), .text_missing = raw[9] >> 7};
    uint32_t tail = first + second;
    if (raw[13] % 16u == 0u) fixed.direction = raw[14];
    if (raw[13] % 16u == 1u) fixed.category = raw[14];
    if (raw[13] % 16u == 2u) tail = tail > 0 ? tail - 1u : 1u;
    current_time = pick_time(raw[15], read_u32(raw + 16));
    (void)fill_tail(tail, raw[14]);
    send(step, &(message){MONEY_LEDGER_ENTRY_ADDED, &fixed, sizeof fixed, tail});
}

static void void_operation(const operation *step) {
    const uint8_t *raw = step->bytes;
    uint32_t length = pick_length(raw[10]);
    money_ledger_entry_voided fixed = {.entry = raw[2] % 8u == 0u ? read_u32(raw + 4) : 1u + raw[3] % (expected.n_entries + 1u),
                                       .voided_by = raw[5], .number = (uint16_t)pick_number(raw[1], expected.n_voids + 1u, read_u32(raw + 12)),
                                       .flags = raw[6] % 4u, .reason_bytes = (uint8_t)length};
    uint32_t tail = raw[13] % 8u == 0u ? length + 1u : length;
    current_time = pick_time(raw[15], read_u32(raw + 16));
    (void)fill_tail(tail, raw[14]);
    send(step, &(message){MONEY_LEDGER_ENTRY_VOIDED, &fixed, sizeof fixed, tail});
}

static void count_operation(const operation *step) {
    const uint8_t *raw = step->bytes;
    uint32_t length = pick_length(raw[10]);
    money_ledger_count_recorded fixed = {.count = pick_number(raw[1], expected.n_counts + 1u, read_u32(raw + 12)),
                                         .night = pick_night(raw[2], read_u32(raw + 4)),
                                         .counted_cents = pick_cents(raw[3], read_u32(raw + 8), 10000000), .recorded_by = raw[5],
                                         .book_cents = raw[6] % 4u == 0u ? INT64_MIN : (int64_t)read_u32(raw + 8) - 100000,
                                         .import_key = raw[7] % 4u, .correction_entry = raw[11] % (expected.n_entries + 2u),
                                         .coins_cents = pick_cents(raw[6], read_u32(raw + 4), 10000000), .note_bytes = (uint16_t)length,
                                         .flags = raw[9] & 15u, .text_missing = raw[9] >> 7};
    uint32_t tail = raw[13] % 8u == 0u ? length + 1u : length;
    for (uint32_t index = 0; index < 9u; index++) fixed.pieces[index] = (uint16_t)(raw[(index + 3u) % 16u] * 41u);
    current_time = pick_time(raw[15], read_u32(raw + 16));
    (void)fill_tail(tail, raw[14]);
    send(step, &(message){MONEY_LEDGER_COUNT_RECORDED, &fixed, sizeof fixed, tail});
}

static void apply(const operation *step) {
    money_ledger_rejected fixed = {.subject = 1, .command = 1, .reason = 1};
    switch (step->bytes[0] % 8u) {
    case 4: void_operation(step); break;
    case 5: count_operation(step); break;
    case 6: current_time = 0; send(step, &(message){MONEY_LEDGER_REJECTED, &fixed, sizeof fixed, 0}); break;
    case 7: count_operation(step); break;
    default: entry_operation(step); break;
    }
}

static void preset_scalars(uint8_t selector, uint32_t raw, money_ledger_shared_ledger *state) {
    static const uint32_t pools[] = {0, LEDGER_SHARED_TEXT_POOL - 1u, LEDGER_SHARED_TEXT_POOL - 800u, LEDGER_SHARED_TEXT_POOL,
                                     UINT32_MAX, 1000};
    state->pool_used = pools[selector % 6u];
    state->n_rejected = raw % 2u == 0u ? UINT32_MAX - raw % 3u : 0;
    state->n_texts_refused = raw % 3u == 0u ? UINT32_MAX - raw % 2u : 0;
    expected.pool_used = state->pool_used;
    expected.n_rejected = state->n_rejected;
    expected.n_refused = state->n_texts_refused;
}

static void check_selectors(const money_ledger_shared_ledger *state) {
    require(model_state_matches(&expected, state));
    require(model_selectors_match(&expected, state, BASE_NIGHT + 1));
    require(model_counts_match(&expected, state));
    require(model_totals_match(&expected, state, INT32_MIN, INT32_MAX));
    require(model_totals_match(&expected, state, BASE_NIGHT, BASE_NIGHT + 2));
    require(model_lookups_match(&expected, state));
    require(model_text_selectors_match(&expected, state));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static money_ledger_shared_ledger before;
    operation step = {.bytes = NULL, .kit = size > 0 && data[0] % KIT_EVERY == 0};
    size_t count = size < HEAD_BYTES ? 0 : (size - HEAD_BYTES) / OP_BYTES;
    const money_ledger_shared_ledger *state = &direct_state;
    model_reset(&expected);
    memset(&direct_state, 0, sizeof direct_state);
    require(!step.kit || ledger_bench_open());
    if (step.kit) state = ledger_bench_ledger();
    if (count > OP_MAX) count = OP_MAX;
    if (size >= HEAD_BYTES && !step.kit) preset_scalars(data[1], read_u32(data + 2), &direct_state);
    for (size_t index = 0; index < count; index++) {
        step.bytes = data + HEAD_BYTES + index * OP_BYTES;
        apply(&step);
        require(model_state_matches(&expected, state));
    }
    check_selectors(state);
    if (step.kit) {
        memcpy(&before, state, sizeof before);
        require(evtest_kit_refold(ledger_bench_kit()) == EVTEST_OK);
        require(memcmp(&before, ledger_bench_ledger(), sizeof before) == 0);
    }
    return 0;
}
