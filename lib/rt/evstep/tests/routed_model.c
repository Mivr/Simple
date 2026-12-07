#include "lib/rt/evstep/tests/routed_model.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { ROUTED_STEPS = 3, STEP_BYTES = 6, HEAD_BYTES = 1 + ROUTED_STEPS * STEP_BYTES, SEQ_APART = 64 };

enum { STALE_AT = 64, STALE_BYTES = 8, STALE = 0xEE };

typedef struct routed_input {
    relay_order order;
    bool empty;
} routed_input;

typedef struct routed_case {
    bool check_states;
    uint32_t start;
    routed_input inputs[ROUTED_STEPS];
    unsigned char tail[RELAY_TAIL_MAX];
} routed_case;

typedef struct routed_outcome {
    evstep_rc result;
    evstep_result step;
    uint32_t full;
} routed_outcome;

static relay_kit *model_kit;
static routed_outcome full_outcomes[ROUTED_STEPS];
static unsigned char full_area[RELAY_AREA_BYTES];
static _Alignas(8) unsigned char reference[RAWFILE_REFERENCE_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static routed_input input_of(const uint8_t *bytes) {
    routed_input input = {.empty = (bytes[0] & 0x80u) != 0};
    input.order = (relay_order){.value = bytes[4] | (uint64_t)bytes[5] << 8, .act = bytes[0] % 5u,
                                .outs = bytes[1] % 6u, .words = bytes[2] % 18u,
                                .tail_bytes = bytes[3] % (RELAY_TAIL_MAX + 1u)};
    return input;
}

static void case_of(const uint8_t *data, size_t size, routed_case *routed) {
    uint8_t head[HEAD_BYTES];
    size_t rest = size > HEAD_BYTES ? size - HEAD_BYTES : 0;
    memset(head, 0, sizeof head);
    memcpy(head, data, size < HEAD_BYTES ? size : HEAD_BYTES);
    memset(routed->tail, 0, sizeof routed->tail);
    if (rest > 0) memcpy(routed->tail, data + HEAD_BYTES, rest < RELAY_TAIL_MAX ? rest : RELAY_TAIL_MAX);
    routed->check_states = (head[0] & 1u) != 0;
    routed->start = (uint32_t)(head[0] >> 1) * 8u;
    for (uint32_t step = 0; step < ROUTED_STEPS; step++) routed->inputs[step] = input_of(head + 1 + step * STEP_BYTES);
}

static bool emits_hold(const routed_input *input) {
    if (input->empty) return true;
    if (input->order.act == RELAY_PEEK) return input->order.words <= HOLD_WORDS_MOST;
    if (input->order.outs > HOLD_OUTS_MOST) return false;
    return input->order.outs == 0 || input->order.words <= HOLD_WORDS_MOST;
}

static bool input_written(const routed_input *input, bool check_states) {
    if (input->empty) return false;
    return input->order.act == RELAY_WRITE || (input->order.act == RELAY_RESEAL && check_states);
}

static void check_outcome(const relay_kit *kit, const routed_input *input, bool check_states, evstep_rc result) {
    bool written = input_written(input, check_states);
    require(relay_guards_hold(kit) && relay_zero_from(kit, kit->area.used));
    require(result == ((emits_hold(input) && !written) ? EVSTEP_DONE : EVSTEP_REFUSED));
    if (result != EVSTEP_REFUSED || !emits_hold(input)) return;
    require(kit->result.reason == EV_REFUSED_SEAL_BROKEN);
    require(kit->result.instance == (check_states ? HOLD_INSTANCE : EV_NO_INSTANCE));
}

static void set_input(relay_kit *kit, const routed_case *routed, uint32_t step) {
    const routed_input *input = &routed->inputs[step];
    if (!routed->check_states) memset(kit->area.bytes + kit->area.used + STALE_AT, STALE, STALE_BYTES);
    if (input->empty) relay_empty_input(kit);
    else relay_order_input(kit, &input->order, routed->tail);
    kit->input.head.seq = RELAY_SEQ + (uint64_t)step * SEQ_APART;
}

static void run_full(const routed_case *routed) {
    relay_reset(model_kit, routed->check_states);
    model_kit->area.used = routed->start;
    for (uint32_t step = 0; step < ROUTED_STEPS; step++) {
        set_input(model_kit, routed, step);
        full_outcomes[step].full = relay_running_bytes(model_kit, false);
        full_outcomes[step].result = relay_run(model_kit, false);
        full_outcomes[step].step = model_kit->result;
        check_outcome(model_kit, &routed->inputs[step], routed->check_states, full_outcomes[step].result);
    }
    memcpy(full_area, model_kit->area.bytes, RELAY_AREA_BYTES);
}

static void compare_step(const relay_kit *kit, const routed_outcome *full, evstep_rc result) {
    const evstep_result *stored = &kit->result;
    uint32_t outputs = full->step.bytes - full->full;
    require(result == full->result && stored->records == full->step.records);
    require(stored->next_seq == full->step.next_seq && stored->reason == full->step.reason);
    require(stored->instance == full->step.instance && stored->kind == full->step.kind);
    require(stored->emit_kind == full->step.emit_kind && stored->at_seq == full->step.at_seq);
    require(stored->bytes == RAWFILE_REFERENCE_BYTES + outputs);
    relay_reference(kit, reference);
    require(memcmp(kit->area.bytes + stored->start, reference, sizeof reference) == 0);
    require(memcmp(kit->area.bytes + stored->start + sizeof reference, full_area + full->step.start + full->full,
                   outputs) == 0);
}

static void run_by_reference(const routed_case *routed) {
    relay_reset(model_kit, routed->check_states);
    model_kit->area.used = routed->start;
    for (uint32_t step = 0; step < ROUTED_STEPS; step++) {
        evstep_rc result;
        set_input(model_kit, routed, step);
        result = relay_run(model_kit, true);
        check_outcome(model_kit, &routed->inputs[step], routed->check_states, result);
        compare_step(model_kit, &full_outcomes[step], result);
    }
}

static void run_driver(const routed_case *routed) {
    static _Alignas(8) unsigned char full_step[SOURCE_STEP_BYTES];
    evstep_rc results[2];
    for (uint32_t form = 0; form < 2; form++) {
        relay_reset(model_kit, routed->check_states);
        relay_driver_input(model_kit, &routed->inputs[0].order, routed->tail);
        results[form] = relay_run(model_kit, form == 1);
        require(results[form] == EVSTEP_DONE && model_kit->area.used <= sizeof full_step);
        if (form == 0) memcpy(full_step, model_kit->area.bytes, model_kit->area.used);
    }
    require(memcmp(full_step, model_kit->area.bytes, model_kit->area.used) == 0);
}

static void run_tight(void) {
    model_kit = relay_open_tight();
    require(model_kit->built == EVPLAN_OK);
    relay_empty_input(model_kit);
    require(relay_run(model_kit, true) == EVSTEP_NO_ROOM && model_kit->area.used == 0);
    model_kit = relay_open();
}

void routed_model_run(const uint8_t *data, size_t size) {
    static routed_case routed;
    if (model_kit == NULL) model_kit = relay_open();
    require(model_kit->built == EVPLAN_OK);
    case_of(data, size, &routed);
    run_full(&routed);
    run_by_reference(&routed);
    run_driver(&routed);
    if ((routed.start & 0x40u) != 0) run_tight();
}
