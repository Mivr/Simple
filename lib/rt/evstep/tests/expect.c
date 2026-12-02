#include "lib/rt/evstep/tests/expect.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static kit_walk expect_walk;

ev_step_refused expect_want(ev_refusal reason, uint16_t kind, uint16_t emit_kind) {
    ev_step_refused want;
    memset(&want, 0, sizeof want);
    want.at_seq = KIT_SEQ;
    want.reason = (uint16_t)reason;
    want.module = ACT_INSTANCE;
    want.kind = kind;
    want.emit_kind = emit_kind;
    return want;
}

static void expect_result_fields(ctest_t *test, const lab_kit *kit, const ev_step_refused *want) {
    CHECK_EQ_U64(test, kit->result.reason, want->reason);
    CHECK_EQ_U64(test, kit->result.instance, want->module);
    CHECK_EQ_U64(test, kit->result.kind, want->kind);
    CHECK_EQ_U64(test, kit->result.emit_kind, want->emit_kind);
    CHECK_EQ_U64(test, kit->result.at_seq, want->at_seq);
}

void expect_refusal(ctest_t *test, const lab_kit *kit, const ev_step_refused *want) {
    ev_head head;
    ev_step_refused got;
    memset(&got, 0xFF, sizeof got);
    CHECK(test, kit_refused_cleanly(kit));
    CHECK(test, kit_refusal(kit, &head, &got));
    CHECK_EQ_U64(test, got.reason, want->reason);
    CHECK_EQ_U64(test, got.module, want->module);
    CHECK_EQ_U64(test, got.kind, want->kind);
    CHECK_EQ_U64(test, got.emit_kind, want->emit_kind);
    CHECK_EQ_U64(test, got.at_seq, want->at_seq);
    CHECK_EQ_U64(test, got.origin_seq, want->origin_seq);
    CHECK_EQ_U64(test, got.origin_system, want->origin_system);
    CHECK_EQ_MEM(test, got.reserved, sizeof got.reserved, want->reserved, sizeof want->reserved);
    expect_result_fields(test, kit, want);
}

void expect_done(ctest_t *test, const lab_kit *kit, uint32_t records) {
    CHECK_EQ_I64(test, kit->result.reason, EV_REFUSED_NONE);
    CHECK(test, kit_walk_area(kit, &expect_walk));
    CHECK_EQ_U64(test, expect_walk.count, records);
    CHECK_EQ_U64(test, kit->result.records, records);
    CHECK_EQ_U64(test, kit->result.next_seq, kit->input.head.seq + records);
    CHECK(test, kit_zero_from(kit, kit->area.used));
    CHECK(test, kit_guards_hold(kit));
}
