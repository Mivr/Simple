#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evstep/tests/relay.h"

enum { REFUSAL_BYTES = EV_STEP_REFUSAL_BYTES, REFERENCE = RAWFILE_REFERENCE_BYTES, ORDER_VALUE = 0x51, PEEK_PAD = 3 };

typedef struct relay_case {
    relay_order order;
    bool empty;
    bool check_states;
    uint32_t used;
    uint32_t crc;
} relay_case;

typedef struct relay_shot {
    evstep_rc result;
    evstep_result step;
    uint32_t used;
    _Alignas(8) unsigned char bytes[RELAY_AREA_BYTES];
} relay_shot;

static relay_shot full_shot;
static relay_shot reference_shot;
static unsigned char tail_text[RELAY_TAIL_MAX];
static _Alignas(8) unsigned char expected[REFERENCE];

static relay_order order_of(uint16_t act, uint16_t outs, uint16_t words, uint16_t tail_bytes) {
    return (relay_order){.value = ORDER_VALUE, .act = act, .outs = outs, .words = words, .tail_bytes = tail_bytes};
}

static relay_case case_of(relay_order order, bool check_states) {
    return (relay_case){.order = order, .empty = false, .check_states = check_states, .used = 0,
                        .crc = relay_origin_crc};
}

static relay_kit *prepare(const relay_case *routed) {
    relay_kit *kit = relay_open();
    relay_reset(kit, routed->check_states);
    memset(tail_text, 't', sizeof tail_text);
    if (routed->empty) relay_empty_input(kit);
    else relay_order_input(kit, &routed->order, tail_text);
    kit->origin.crc = routed->crc;
    kit->area.used = routed->used;
    return kit;
}

static relay_kit *shoot(const relay_case *routed, bool by_reference, relay_shot *shot) {
    relay_kit *kit = prepare(routed);
    shot->result = relay_run(kit, by_reference);
    shot->step = kit->result;
    shot->used = kit->area.used;
    memcpy(shot->bytes, kit->area.bytes, RELAY_AREA_BYTES);
    return kit;
}

static void expect_same_step(ctest_t *test, const relay_shot *full, const relay_shot *stored) {
    CHECK_EQ_I64(test, stored->result, full->result);
    CHECK_EQ_U64(test, stored->step.records, full->step.records);
    CHECK_EQ_U64(test, stored->step.next_seq, full->step.next_seq);
    CHECK_EQ_I64(test, stored->step.reason, full->step.reason);
    CHECK_EQ_U64(test, stored->step.instance, full->step.instance);
    CHECK_EQ_U64(test, stored->step.emit_kind, full->step.emit_kind);
}

static void expect_stored_by_reference(ctest_t *test, const relay_case *routed) {
    relay_kit *kit = shoot(routed, false, &full_shot);
    uint32_t start = routed->used;
    uint32_t full = relay_running_bytes(kit, false);
    uint32_t outputs = full_shot.used - start - full;
    kit = shoot(routed, true, &reference_shot);
    expect_same_step(test, &full_shot, &reference_shot);
    CHECK_EQ_U64(test, reference_shot.used, start + REFERENCE + outputs);
    CHECK_EQ_U64(test, reference_shot.step.bytes, REFERENCE + outputs);
    CHECK_EQ_U64(test, reference_shot.step.start, start);
    relay_reference(kit, expected);
    CHECK_EQ_MEM(test, reference_shot.bytes + start, REFERENCE, expected, REFERENCE);
    CHECK_EQ_MEM(test, reference_shot.bytes + start + REFERENCE, outputs, full_shot.bytes + start + full, outputs);
    CHECK(test, relay_zero_from(kit, reference_shot.used) && relay_guards_hold(kit));
}

static void t_a_routed_input_runs_on_a_copy_in_the_area(ctest_t *test) {
    for (uint32_t mode = 0; mode < 4; mode++) {
        relay_case routed = case_of(order_of(RELAY_QUIET, 1, 2, 13), (mode & 1u) != 0);
        relay_kit *kit;
        routed.used = 256;
        kit = shoot(&routed, mode >= 2, &reference_shot);
        CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
        CHECK_EQ_I64(test, reference_shot.result, EVSTEP_DONE);
        CHECK(test, relay_last.handled == kit->area.bytes + 256 + 64);
        CHECK(test, relay_last.folded == relay_last.handled);
        CHECK_EQ_U64(test, relay_last.calls, 1);
        CHECK_EQ_U64(test, relay_tally().last, ORDER_VALUE);
        CHECK_EQ_U64(test, relay_tally().orders, 1);
        CHECK_EQ_U64(test, relay_tally().outs, 1);
    }
}

static void t_a_routed_step_is_stored_as_its_reference_and_outputs(ctest_t *test) {
    static const uint16_t tails[] = {0, 1, 7, 8, 9, 100, RELAY_TAIL_MAX};
    for (uint32_t tail = 0; tail < sizeof tails / sizeof tails[0]; tail++) {
        for (uint16_t outs = 0; outs <= HOLD_OUTS_MOST; outs += 2) {
            relay_case routed = case_of(order_of(RELAY_QUIET, outs, outs * 4u, tails[tail]), (outs & 2u) != 0);
            routed.used = 8u * tail;
            expect_stored_by_reference(test, &routed);
            CHECK_EQ_I64(test, reference_shot.result, EVSTEP_DONE);
            CHECK_EQ_U64(test, reference_shot.step.records, 1u + outs);
            routed.check_states = !routed.check_states;
            expect_stored_by_reference(test, &routed);
        }
    }
}

static void expect_refusal(ctest_t *test, const relay_shot *shot, uint32_t offset, ev_step_refused *refusal) {
    rawfile_record record;
    CHECK(test, rawfile_parse(shot->bytes + offset, shot->used - offset, offset, &record));
    CHECK_EQ_U64(test, record.type, RAWFILE_EVENT);
    CHECK_EQ_U64(test, record.head.kind, EV_KIND_STEP_REFUSED);
    CHECK_EQ_U64(test, record.head.seq, RELAY_SEQ + 1u);
    CHECK_EQ_U64(test, record.head.cause, RELAY_SEQ);
    CHECK_EQ_U64(test, record.size, REFUSAL_BYTES);
    CHECK_EQ_U64(test, shot->used, offset + REFUSAL_BYTES);
    memcpy(refusal, record.payload, sizeof *refusal);
    CHECK_EQ_U64(test, refusal->origin_seq, RELAY_ORIGIN_SEQ);
    CHECK_EQ_U64(test, refusal->origin_system, SOURCE_SYSTEM + 1u);
    CHECK_EQ_U64(test, refusal->kind, RELAY_ORDER);
    CHECK_EQ_U64(test, refusal->at_seq, RELAY_SEQ);
}

static void expect_broken_seal(ctest_t *test, uint16_t act, bool check_states) {
    relay_case routed = case_of(order_of(act, 2, 1, 21), check_states);
    uint16_t module = check_states ? HOLD_INSTANCE : EV_NO_INSTANCE;
    ev_step_refused refusal;
    expect_stored_by_reference(test, &routed);
    CHECK_EQ_I64(test, reference_shot.result, EVSTEP_REFUSED);
    expect_refusal(test, &reference_shot, REFERENCE, &refusal);
    CHECK_EQ_U64(test, refusal.reason, EV_REFUSED_SEAL_BROKEN);
    CHECK_EQ_U64(test, refusal.module, module);
    CHECK_EQ_U64(test, refusal.emit_kind, EV_NO_KIND);
    expect_refusal(test, &full_shot, 64u + 40u, &refusal);
    CHECK_EQ_U64(test, refusal.module, module);
    CHECK_EQ_U64(test, reference_shot.step.instance, module);
}

static void t_a_write_into_the_input_copy_is_refused_as_a_broken_seal(ctest_t *test) {
    expect_broken_seal(test, RELAY_WRITE, false);
    expect_broken_seal(test, RELAY_WRITE, true);
    expect_broken_seal(test, RELAY_RESEAL, true);
}

static void t_a_resealed_input_write_without_the_flag_is_not_seen_live(ctest_t *test) {
    relay_case routed = case_of(order_of(RELAY_RESEAL, 2, 1, 21), false);
    expect_stored_by_reference(test, &routed);
    CHECK_EQ_I64(test, reference_shot.result, EVSTEP_DONE);
    CHECK_EQ_I64(test, full_shot.result, EVSTEP_DONE);
    CHECK(test, memcmp(full_shot.bytes + 64, &routed.order, sizeof routed.order) != 0);
}

static void expect_peek(ctest_t *test, const relay_shot *shot, uint32_t first, uint32_t copy_at) {
    _Alignas(8) unsigned char output[64];
    memcpy(output, shot->bytes + first, sizeof output);
    memset(output, 0, 4);
    memset(output + 24, 0, 8);
    for (uint32_t index = 0; index < PEEK_PAD; index++) CHECK_EQ_U64(test, shot->bytes[copy_at + index], 0);
    CHECK_EQ_MEM(test, shot->bytes + copy_at + PEEK_PAD, sizeof output, output, sizeof output);
}

static void t_a_read_past_the_input_copy_sees_its_padding_then_the_outputs(ctest_t *test) {
    relay_case routed = case_of(order_of(RELAY_PEEK, 0, HOLD_WORDS_MOST, 5), true);
    uint32_t copy_at = REFERENCE + 64u + 64u;
    expect_stored_by_reference(test, &routed);
    CHECK_EQ_I64(test, reference_shot.result, EVSTEP_DONE);
    CHECK_EQ_U64(test, reference_shot.step.records, 3);
    expect_peek(test, &reference_shot, REFERENCE, copy_at);
    expect_peek(test, &full_shot, 88, 88u + 64u + 64u);
    CHECK_EQ_MEM(test, reference_shot.bytes + copy_at, 128, full_shot.bytes + 88u + 128u, 128);
    routed.check_states = false;
    expect_stored_by_reference(test, &routed);
    expect_peek(test, &reference_shot, REFERENCE, copy_at);
}

static void t_a_refused_routed_step_is_its_reference_and_the_refusal(ctest_t *test) {
    for (uint32_t mode = 0; mode < 2; mode++) {
        relay_case routed = case_of(order_of(RELAY_QUIET, HOLD_OUTS_MOST + 1u, 3, 50), mode == 1);
        ev_step_refused refusal;
        routed.used = 64;
        expect_stored_by_reference(test, &routed);
        CHECK_EQ_I64(test, reference_shot.result, EVSTEP_REFUSED);
        CHECK_EQ_U64(test, reference_shot.step.bytes, REFERENCE + REFUSAL_BYTES);
        expect_refusal(test, &reference_shot, 64u + REFERENCE, &refusal);
        CHECK_EQ_U64(test, refusal.reason, EV_REFUSED_TOO_MANY_EMITS);
        CHECK_EQ_U64(test, refusal.module, HOLD_INSTANCE);
        CHECK_EQ_U64(test, refusal.emit_kind, HOLD_OUT);
        CHECK_EQ_U64(test, relay_last.calls, 1);
    }
}

static void t_a_routed_empty_input_moves_its_outputs_up_8_in_its_room(ctest_t *test) {
    relay_case routed = {.empty = true, .check_states = true, .used = 1024, .crc = relay_origin_crc};
    relay_kit *kit;
    for (uint32_t mode = 0; mode < 2; mode++) {
        routed.check_states = mode == 1;
        expect_stored_by_reference(test, &routed);
        CHECK_EQ_I64(test, reference_shot.result, EVSTEP_DONE);
        CHECK_EQ_U64(test, reference_shot.used, 1024u + REFERENCE + EMPTY_OUTS * EMPTY_OUT_BYTES);
        CHECK_EQ_U64(test, full_shot.used + 8u, reference_shot.used);
    }
    kit = prepare(&routed);
    kit->engine.check_states = false;
    memset(kit->area.bytes + 1024u + 64u, 0xEE, 16);
    CHECK_EQ_I64(test, relay_run(kit, true), EVSTEP_DONE);
    relay_reference(kit, expected);
    CHECK_EQ_MEM(test, kit->area.bytes + 1024, REFERENCE, expected, REFERENCE);
    for (uint32_t room = EMPTY_RESERVATION - 1u; room <= EMPTY_RESERVATION; room++) {
        kit = prepare(&routed);
        kit->area.cap = kit->area.used + room;
        CHECK_EQ_I64(test, relay_run(kit, true), room < EMPTY_RESERVATION ? EVSTEP_NO_ROOM : EVSTEP_DONE);
        CHECK(test, room < EMPTY_RESERVATION || kit->area.used == 1024u + REFERENCE + EMPTY_OUTS * EMPTY_OUT_BYTES);
        CHECK(test, relay_zero_from(kit, kit->area.used) && relay_guards_hold(kit));
    }
}

static void expect_fits_its_room(ctest_t *test, const relay_case *routed, uint32_t room, bool by_reference) {
    relay_kit *kit = prepare(routed);
    kit->area.cap = kit->area.used + room;
    CHECK_EQ_I64(test, relay_run(kit, by_reference), EVSTEP_DONE);
    kit = prepare(routed);
    kit->area.cap = kit->area.used + room - 1u;
    CHECK_EQ_I64(test, relay_run(kit, by_reference), EVSTEP_NO_ROOM);
    CHECK(test, relay_zero_from(kit, 0) && relay_guards_hold(kit));
}

static void t_the_reservation_of_a_routed_kind_is_unchanged(ctest_t *test) {
    relay_case routed = case_of(order_of(RELAY_QUIET, HOLD_OUTS_MOST, HOLD_WORDS_MOST, RELAY_TAIL_MAX), true);
    relay_kit *kit = relay_open();
    relay_case empty = {.empty = true, .check_states = true, .used = 0, .crc = 0};
    CHECK_EQ_U64(test, evstep_reservation(&kit->plan, RELAY_SYSTEM, RELAY_ORDER, true), ORDER_RESERVATION);
    CHECK_EQ_U64(test, evstep_reservation(&kit->plan, RELAY_SYSTEM, RELAY_EMPTY, true), EMPTY_RESERVATION);
    for (uint32_t mode = 0; mode < 2; mode++) {
        expect_fits_its_room(test, &routed, ORDER_RESERVATION, mode == 1);
        expect_fits_its_room(test, &empty, EMPTY_RESERVATION, mode == 1);
    }
    routed.used = 512;
    expect_stored_by_reference(test, &routed);
    CHECK_EQ_U64(test, full_shot.used - 512u, ORDER_RESERVATION - REFUSAL_BYTES);
    CHECK_EQ_U64(test, reference_shot.used - 512u, ORDER_RESERVATION - REFUSAL_BYTES - 280u + REFERENCE);
}

static void t_the_reference_carries_the_origins_crc(ctest_t *test) {
    static const uint32_t crcs[] = {0, 1, 0x89ABCDEFu, UINT32_MAX};
    for (uint32_t index = 0; index < sizeof crcs / sizeof crcs[0]; index++) {
        relay_case routed = case_of(order_of(RELAY_QUIET, (uint16_t)(index * 2u), 1, 3), index % 2u == 0);
        uint32_t stored;
        routed.crc = crcs[index];
        expect_stored_by_reference(test, &routed);
        memcpy(&stored, reference_shot.bytes + 64, sizeof stored);
        CHECK_EQ_U64(test, stored, crcs[index]);
        CHECK_EQ_I64(test, reference_shot.result, index * 2u > HOLD_OUTS_MOST ? EVSTEP_REFUSED : EVSTEP_DONE);
        routed.empty = true;
        expect_stored_by_reference(test, &routed);
        memcpy(&stored, reference_shot.bytes + 64, sizeof stored);
        CHECK_EQ_U64(test, stored, crcs[index]);
    }
}

static void t_a_routed_input_past_a_bench_step_is_no_room(ctest_t *test) {
    relay_kit *kit = relay_open_tight();
    CHECK_EQ_I64(test, kit->built, EVPLAN_OK);
    relay_reset(kit, false);
    relay_empty_input(kit);
    CHECK_EQ_I64(test, relay_run(kit, true), EVSTEP_NO_ROOM);
    CHECK_EQ_U64(test, kit->area.used, 0);
    CHECK(test, relay_zero_from(kit, 0) && relay_guards_hold(kit));
    CHECK_EQ_I64(test, relay_run(kit, false), EVSTEP_REFUSED);
    CHECK_EQ_U64(test, kit->area.used, 64u + REFUSAL_BYTES);
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_OVER_BUDGET);
}

CTEST_SUITE("evstep_routed", {"a_routed_input_runs_on_a_copy_in_the_area", t_a_routed_input_runs_on_a_copy_in_the_area},
            {"a_routed_step_is_stored_as_its_reference_and_outputs",
             t_a_routed_step_is_stored_as_its_reference_and_outputs},
            {"a_write_into_the_input_copy_is_refused_as_a_broken_seal",
             t_a_write_into_the_input_copy_is_refused_as_a_broken_seal},
            {"a_resealed_input_write_without_the_flag_is_not_seen_live",
             t_a_resealed_input_write_without_the_flag_is_not_seen_live},
            {"a_read_past_the_input_copy_sees_its_padding_then_the_outputs",
             t_a_read_past_the_input_copy_sees_its_padding_then_the_outputs},
            {"a_refused_routed_step_is_its_reference_and_the_refusal",
             t_a_refused_routed_step_is_its_reference_and_the_refusal},
            {"a_routed_empty_input_moves_its_outputs_up_8_in_its_room",
             t_a_routed_empty_input_moves_its_outputs_up_8_in_its_room},
            {"the_reservation_of_a_routed_kind_is_unchanged", t_the_reservation_of_a_routed_kind_is_unchanged},
            {"the_reference_carries_the_origins_crc", t_the_reference_carries_the_origins_crc},
            {"a_routed_input_past_a_bench_step_is_no_room", t_a_routed_input_past_a_bench_step_is_no_room})
