#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/tests/need.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    OP_BYTES = 4,
    OPS_PER_RUN = 24,
    OP_SET = 0,
    OP_TICK,
    OP_START,
    OP_REFUSED,
    OP_PRESET,
    OP_MODE,
    OP_FLIP,
    OP_COUNT,
    MODE_COUNT = NEED_MODE_FOLD_DROPS + 1
};

typedef struct fuzz_op {
    uint8_t code;
    uint8_t first;
    uint8_t second;
    uint8_t third;
} fuzz_op;

static evtest_kit fuzz_kit;
static bool fuzz_excused;
static bool fuzz_alive;
static need_state fuzz_refusal;
static need_state fuzz_before;
static evtest_need fuzz_before_need;
static uint32_t fuzz_at_s;
static uint32_t fuzz_pending;
static need_set fuzz_last;
static const uint32_t fuzz_values[] = {0, 1, 2, 3, 59, 60, 61, 3599, 3600, 3601, UINT32_MAX, 5, 5u + (1u << 24)};
static const uint32_t fuzz_counts[] = {0, 1, 2, UINT32_MAX};
static const uint32_t fuzz_seconds[] = {0, 1, 2, 7, 3600, UINT32_MAX};

static void require(bool holds, uint32_t site) {
    if (holds) return;
    fprintf(stderr, "need fuzz: check %u failed\n", (unsigned)site);
    abort();
}

static uint32_t pick(const uint32_t *table, size_t count, uint8_t index) {
    return table[index % count];
}

static bool known_of(const fuzz_op *command) {
    return command->code == OP_TICK || (command->third & 1u) == 0;
}

static int64_t time_of(const fuzz_op *command) {
    return known_of(command) ? NEED_TIME : INT64_MIN;
}

static need_state shape_of(const evtest_kit *kit) {
    need_state shape = *need_state_of(kit);
    shape.wake_s = 0;
    return shape;
}

static evtest_rc run_op(const fuzz_op *command) {
    need_set order = {.due_s = pick(fuzz_values, 13, command->first), .owed = pick(fuzz_counts, 4, command->second),
                      .data_time = command->third >> 7, .refuse = 0};
    need_state preset = {.due_s = order.due_s, .wake_s = pick(fuzz_values, 13, command->third), .owed = order.owed,
                         .data_time = command->third >> 7};
    switch (command->code) {
    case OP_TICK:
        fuzz_at_s = pick(fuzz_seconds, 6, command->second);
        return need_step_tick(&fuzz_kit, pick(fuzz_counts, 4, command->first), fuzz_at_s);
    case OP_START:
        return need_step_start(&fuzz_kit, 1u + command->first, time_of(command));
    case OP_FLIP:
        order = fuzz_last;
        order.due_s ^= 1u << (command->first % 32u);
        return need_step_set(&fuzz_kit, &order, time_of(command));
    case OP_REFUSED:
        fuzz_last = order;
        order.refuse = 1;
        return need_step_set(&fuzz_kit, &order, time_of(command));
    case OP_PRESET:
        need_preset(&fuzz_kit, &preset);
        return EVTEST_OK;
    default:
        fuzz_last = order;
        return need_step_set(&fuzz_kit, &order, time_of(command));
    }
}

static bool is_set(const fuzz_op *command) {
    return command->code == OP_SET || command->code == OP_FLIP;
}

static bool judged_op(const fuzz_op *command) {
    return is_set(command) || command->code == OP_TICK || command->code == OP_START;
}

static void check_wake(const fuzz_op *command, const evtest_need *need) {
    evtest_wake_record wake = {0};
    uint32_t after_s = is_set(command) && !need->data_time ? 1u : need->seconds;
    require(evtest_wake(&fuzz_kit.bench, 0, &wake), 9);
    require(wake.after_s == after_s, 10);
    require(wake.from_s == (command->code == OP_TICK ? fuzz_at_s : 0u), 11);
}

static void check_outputs(void) {
    ev_head head;
    uint32_t count = evtest_output_count(&fuzz_kit.bench);
    uint32_t raw = fuzz_kit.bench.outputs;
    require(count + evtest_wake_count(&fuzz_kit.bench) == raw, 12);
    for (uint32_t index = 0; index < count; index++) {
        require(evtest_output(&fuzz_kit.bench, index, &head, NULL) && head.kind != NEED_WAKE, 13);
    }
    require(!evtest_output(&fuzz_kit.bench, count, NULL, NULL), 14);
}

static void check_idle(const fuzz_op *command) {
    need_state shape = shape_of(&fuzz_kit);
    bool idle = fuzz_before_need.seconds == 1 && evtest_output_count(&fuzz_kit.bench) == 0;
    if (command->code != OP_TICK) return;
    require(!idle || memcmp(&shape, &fuzz_before, sizeof shape) != 0, 15);
}

static void check_model(const fuzz_op *command) {
    const need_state *state = need_state_of(&fuzz_kit);
    evtest_need need = need_of(state, known_of(command));
    uint32_t wakes = evtest_wake_count(&fuzz_kit.bench);
    if (fuzz_excused) return;
    require(wakes <= 1, 1);
    if (!is_set(command)) require(wakes == (need.seconds != 0 ? 1u : 0u), 2);
    if (need.seconds != 0) require(state->wake_s != 0 && state->wake_s <= need.seconds, 3);
    if (wakes != 0) require(need.seconds != 0, 4);
    if (wakes != 0) check_wake(command, &need);
}

static void check_accepted(const fuzz_op *command) {
    check_outputs();
    if (!judged_op(command)) return;
    check_model(command);
    check_idle(command);
}

static void check_missing(const fuzz_op *command) {
    evtest_need need = need_of(need_state_of(&fuzz_kit), known_of(command));
    bool wanted = !is_set(command) || fuzz_pending == 0 || need.seconds < fuzz_pending;
    if (fuzz_excused || evtest_wake_count(&fuzz_kit.bench) != 0 || need.seconds == 0 || !wanted) return;
    require(evtest_kit_need_fault(&fuzz_kit) == EVTEST_NEED_WAKE_MISSING, 17);
}

static bool known_result(evtest_rc result) {
    static const evtest_rc allowed[] = {EVTEST_OK, EVTEST_REFUSED, EVTEST_NEED, EVTEST_MEMORY, EVTEST_ARG};
    for (size_t index = 0; index < sizeof allowed / sizeof allowed[0]; index++) {
        if (allowed[index] == result) return true;
    }
    return false;
}

static bool hooked(evtest_rc result) {
    return result == EVTEST_OK || result == EVTEST_REFUSED || result == EVTEST_NEED;
}

static void settle(const fuzz_op *command, evtest_rc result) {
    need_state shape = shape_of(&fuzz_kit);
    if (command->code == OP_TICK || command->code == OP_START) fuzz_excused = false;
    if (memcmp(&shape, &fuzz_refusal, sizeof shape) != 0) fuzz_excused = false;
    if (result != EVTEST_REFUSED) return;
    fuzz_excused = true;
    fuzz_refusal = shape;
}

static void judge_step(const fuzz_op *command, evtest_rc result) {
    if (need_mode == NEED_MODE_RIGHT && judged_op(command)) require(result != EVTEST_NEED, 7);
    settle(command, result);
    if (judged_op(command) && fuzz_excused) require(result != EVTEST_NEED, 16);
    if (result == EVTEST_OK) check_accepted(command);
    if (result == EVTEST_NEED && judged_op(command)) check_missing(command);
}

static void follow(const fuzz_op *command, evtest_rc result) {
    require(known_result(result), 5);
    if (evtest_kit_spoiled(&fuzz_kit)) fuzz_alive = false;
    if (command->code == OP_PRESET) return;
    require((result == EVTEST_NEED) == (evtest_kit_need_fault(&fuzz_kit) != EVTEST_NEED_OK), 6);
    if (!fuzz_alive || !hooked(result)) return;
    judge_step(command, result);
}

static void apply(const fuzz_op *command) {
    evtest_rc result;
    if (command->code == OP_MODE) {
        need_mode = command->first % MODE_COUNT;
        if ((command->second & 1u) != 0) need_mode = NEED_MODE_RIGHT;
        return;
    }
    fuzz_before = shape_of(&fuzz_kit);
    fuzz_pending = need_state_of(&fuzz_kit)->wake_s;
    fuzz_before_need = need_of(need_state_of(&fuzz_kit), known_of(command));
    result = run_op(command);
    follow(command, result);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t offset = 0;
    uint32_t ops = 0;
    memset(&fuzz_kit, 0, sizeof fuzz_kit);
    memset(&fuzz_last, 0, sizeof fuzz_last);
    require(need_open(&fuzz_kit), 8);
    fuzz_alive = true;
    fuzz_excused = false;
    fuzz_refusal = shape_of(&fuzz_kit);
    while (size - offset >= OP_BYTES && ops < OPS_PER_RUN && fuzz_alive) {
        fuzz_op command = {.code = (uint8_t)(data[offset] % OP_COUNT), .first = data[offset + 1],
                      .second = data[offset + 2], .third = data[offset + 3]};
        apply(&command);
        offset += OP_BYTES;
        ops++;
    }
    return 0;
}
