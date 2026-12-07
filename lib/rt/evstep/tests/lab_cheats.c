#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/lab.h"
#include "lib/rt/rawfile/rawfile.h"

typedef struct cheat_call {
    const ev_view *view;
    const probe_go *event;
    ev_out *out;
} cheat_call;

typedef void (*cheat_fn)(const cheat_call *call);

static bool cheating(void) {
    return lab_remembered.cheats && lab_remembered.cheat != CHEAT_NONE;
}

static void report(ev_out *out, uint32_t value) {
    probe_second second = {.index = value % (INDEX_HIGH + 1u), .seen = 0, .reserved = 0};
    probe_emit_second(out, &second);
}

static void reseal(unsigned char *payload) {
    unsigned char *record = payload - EV_RECORD_EVENT_OVERHEAD;
    uint32_t size;
    memcpy(&size, record + sizeof(uint32_t), sizeof size);
    (void)rawfile_seal(record, size);
}

void lab_change(unsigned char *payload, uint32_t offset) {
    if (payload == NULL) return;
    payload[offset] = (unsigned char)(payload[offset] + 1u);
    lab_remembered.cheated = true;
    if (lab_remembered.cheat == CHEAT_RESEAL) reseal(payload);
}

static void emit_first(ev_out *out, uint32_t index, uint16_t act) {
    probe_first first = {.index = index, .seen = 0, .act = act, .note_bytes = 0};
    if (probe_emit_first(out, &first, 0) != NULL) ev_commit(out);
}

static void go_handled_change(const cheat_call *call) {
    unsigned char *bytes = (unsigned char *)(uintptr_t)lab_remembered.handled;
    if (!cheating()) {
        report(call->out, bytes[offsetof(probe_go, arg)]);
        return;
    }
    lab_change(bytes, offsetof(probe_go, arg));
}

static void go_input_change(const cheat_call *call) {
    lab_remembered.input_payload = lab_remembered.handled;
    emit_first(call->out, 5, FIRST_INPUT_CHANGE);
}

static void go_earlier_change(const cheat_call *call) {
    if (lab_remembered.earlier != NULL) {
        if (cheating()) lab_change(lab_remembered.earlier, offsetof(probe_go, arg));
        return;
    }
    emit_first(call->out, 6, FIRST_KEEP);
    emit_first(call->out, 7, FIRST_EARLIER_CHANGE);
}

static void go_stray(const cheat_call *call) {
    uint16_t note = cheating() ? 0 : 1;
    probe_first first = {.index = 1, .seen = 0, .act = FIRST_PAIR, .note_bytes = note};
    unsigned char *tail = probe_emit_first(call->out, &first, note);
    if (tail == NULL) return;
    if (note == 1) tail[0] = FILL_BYTE;
    ev_commit(call->out);
    if (note == 1) return;
    tail[lab_stray_offset(lab_remembered.cheat)] = STRAY_BYTE;
    lab_remembered.cheated = true;
}

static void go_scratch_past(const cheat_call *call) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(call->out, &bytes);
    if (scratch == NULL) return;
    memset(scratch, FILL_BYTE, bytes);
    if (!cheating()) return;
    scratch[bytes] = FILL_BYTE;
    lab_remembered.cheated = true;
}

static void go_plan(const cheat_call *call) {
    uint8_t choice = (uint8_t)(call->event->act - GO_OWN_VIEW);
    if (cheating()) {
        lab_bump_plan(call->view, choice);
        return;
    }
    report(call->out, choice);
}

static void go_other_system(const cheat_call *call) {
    desk_kept *kept = lab_kept_state();
    if (!cheating()) {
        report(call->out, (uint32_t)kept->notes);
        return;
    }
    kept->notes++;
    lab_remembered.cheated = true;
}

static void go_fold(const cheat_call *call) {
    lab_remembered.fold_target = (uint16_t)(FOLD_OTHER_STATE + (call->event->act - GO_FOLD_OTHER_STATE));
}

static void go_fill(const cheat_call *call) {
    uint32_t len = call->event->arg;
    probe_first first = {.index = INDEX_HIGH, .seen = UINT32_MAX, .act = FIRST_QUIET, .note_bytes = 0};
    probe_second second = {.index = INDEX_HIGH, .seen = UINT16_MAX, .reserved = 0};
    unsigned char *bytes;
    if (len == 0) {
        probe_emit_second(call->out, &second);
        return;
    }
    first.note_bytes = (uint16_t)(len > sizeof first ? len - sizeof first : 0);
    bytes = ev_reserve(call->out, PROBE_FIRST, len);
    if (bytes == NULL) return;
    memcpy(bytes, &first, sizeof first);
    memset(bytes + sizeof first, FILL_BYTE, first.note_bytes);
    ev_commit(call->out);
}

static const cheat_fn cheat_acts[] = {go_handled_change, go_input_change, go_earlier_change, go_stray,
                                      go_scratch_past,   go_plan,         go_plan,           go_plan,
                                      go_plan,           go_other_system, go_fold,           go_fold,
                                      go_fold,           go_fold,         go_fill};

_Static_assert(sizeof cheat_acts / sizeof cheat_acts[0] == GO_ACT_COUNT - GO_HANDLED_CHANGE, "one cheat per act");

void lab_go_cheat(const ev_view *view, const probe_go *event, ev_out *out) {
    cheat_call call = {.view = view, .event = event, .out = out};
    if (event->act < GO_HANDLED_CHANGE || event->act >= GO_ACT_COUNT) return;
    if (event->act != GO_FILL) lab_remembered.cheat = event->arg;
    cheat_acts[event->act - GO_HANDLED_CHANGE](&call);
}

void lab_first_cheat(const ev_view *view, const probe_first *event, ev_out *out) {
    unsigned char *target = (unsigned char *)(uintptr_t)lab_remembered.input_payload;
    uint32_t offset = offsetof(probe_go, arg);
    (void)view;
    if (event->act == FIRST_KEEP) {
        lab_remembered.earlier = (unsigned char *)(uintptr_t)lab_remembered.handled;
        return;
    }
    if (event->act == FIRST_EARLIER_CHANGE) {
        target = lab_remembered.earlier;
        offset = offsetof(probe_first, seen);
    }
    if (target == NULL) return;
    if (cheating()) lab_change(target, offset);
    else report(out, target[offset]);
}

static void bump_table(const evplan *plan, uint8_t choice) {
    evplan_counts counts;
    evplan_instance *watch = evplan_instance_at(plan, LAB_SYSTEM, WATCH_INSTANCE);
    if (!evplan_need(plan->application, &counts) || counts.kinds == 0 || counts.refs == 0 || watch == NULL) return;
    lab_remembered.cheated = true;
    if (choice == 1) watch->reads[0].bytes++;
    if (choice == 2) plan->tables.kinds[counts.kinds - 1u].reserved++;
    if (choice == 3) plan->tables.refs[counts.refs - 1u].route++;
}

void lab_bump_plan(const ev_view *view, uint8_t choice) {
    ev_view *own = (ev_view *)(uintptr_t)view;
    if (lab_remembered.plan == NULL) return;
    if (choice % 4u != 0) {
        bump_table(lab_remembered.plan, (uint8_t)(choice % 4u));
        return;
    }
    own->tail_bytes++;
    lab_remembered.cheated = true;
}

uint32_t lab_stray_offset(uint16_t stray) {
    static const uint32_t offsets[STRAY_COUNT] = {0, STRAY_AFTER_RECORD, LAB_GUARD_BYTES - 1u, LAB_GUARD_BYTES,
                                                  LAB_GUARD_BYTES + 512u, WIDE_STEP_BYTES};
    return stray < STRAY_COUNT ? offsets[stray] : 0;
}

static uint32_t fold_read(uint16_t target, const unsigned char *payload) {
    if (target == FOLD_OTHER_STATE) return (uint32_t)lab_kept_state()->notes;
    if (target == FOLD_RECORD) return payload[0];
    if (target == FOLD_PLAN) return lab_remembered.plan == NULL ? 0 : lab_remembered.plan->tables.kinds[0].reserved;
    return payload[LAB_STEP_BYTES];
}

static void fold_write(uint16_t target, const unsigned char *payload) {
    unsigned char *bytes = (unsigned char *)(uintptr_t)payload;
    lab_remembered.cheated = true;
    if (target == FOLD_OTHER_STATE) lab_kept_state()->notes++;
    if (target == FOLD_RECORD) bytes[0] = (unsigned char)(bytes[0] + 1u);
    if (target == FOLD_PLAN) lab_bump_plan(NULL, 2);
    if (target == FOLD_WINDOW) bytes[LAB_STEP_BYTES] = STRAY_BYTE;
}

void lab_fold_cheat(probe_seen *seen, const unsigned char *payload) {
    uint16_t target = lab_remembered.fold_target;
    lab_remembered.fold_target = FOLD_NONE;
    if (target == FOLD_NONE || target >= FOLD_COUNT) return;
    if (cheating()) fold_write(target, payload);
    else seen->reserved = fold_read(target, payload);
}
