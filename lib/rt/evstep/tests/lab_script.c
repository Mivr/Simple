#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/tests/lab.h"

typedef struct script_run {
    const ev_view *view;
    ev_out *out;
    const unsigned char *script;
    uint32_t bytes;
    uint32_t cursor;
    unsigned char *last;
    uint32_t last_room;
    bool stop;
} script_run;

typedef void (*script_op)(script_run *run);

static uint8_t next_byte(script_run *run) {
    if (run->script == NULL || run->cursor >= run->bytes) {
        run->stop = true;
        return 0;
    }
    return run->script[run->cursor++];
}

static void remember(script_run *run, unsigned char *bytes, uint32_t len) {
    if (bytes == NULL) return;
    run->last = bytes;
    run->last_room = (len + 7u) & ~7u;
}

static void op_first(script_run *run) {
    uint32_t note = next_byte(run) % (FIRST_NOTE_MAX + 1u);
    uint32_t index = next_byte(run) * 4u;
    uint16_t act = next_byte(run) % 2u == 0 ? FIRST_QUIET : FIRST_SCRIPT;
    probe_first first = {.index = index, .seen = 0, .act = act, .note_bytes = (uint16_t)note};
    uint32_t copied = run->bytes - run->cursor < note ? run->bytes - run->cursor : note;
    unsigned char *bytes = ev_reserve(run->out, PROBE_FIRST, (uint32_t)sizeof first + note);
    if (bytes == NULL) return;
    memcpy(bytes, &first, sizeof first);
    if (copied > 0) memcpy(bytes + sizeof first, run->script + run->cursor, copied);
    run->cursor += copied;
    remember(run, bytes, (uint32_t)sizeof first + note);
}

static void op_second(script_run *run) {
    uint32_t index = next_byte(run) * 5u;
    probe_second second = {.index = index, .seen = next_byte(run), .reserved = 0};
    unsigned char *bytes = ev_reserve(run->out, PROBE_SECOND, sizeof second);
    if (bytes == NULL) return;
    memcpy(bytes, &second, sizeof second);
    remember(run, bytes, sizeof second);
}

static void op_stray_kind(script_run *run) {
    remember(run, ev_reserve(run->out, PROBE_STRAY, sizeof(probe_stray)), sizeof(probe_stray));
}

static void op_commit(script_run *run) {
    ev_commit(run->out);
}

static void op_write(script_run *run) {
    uint8_t offset = next_byte(run);
    uint8_t value = next_byte(run);
    if (run->last != NULL && run->last_room > 0) run->last[offset % run->last_room] = value;
}

static void op_head(script_run *run) {
    uint8_t offset = next_byte(run);
    uint8_t value = next_byte(run);
    if (run->last != NULL) run->last[-(int)(1u + offset % EV_HEAD_BYTES)] = value;
}

static void op_state(script_run *run) {
    probe_seen *seen = (probe_seen *)(uintptr_t)ev_view_state(run->view, 0, sizeof(probe_seen));
    if (!lab_remembered.cheats || seen == NULL) return;
    seen->reserved += 1u;
    lab_remembered.cheated = true;
}

static void change_handled(script_run *run, uint16_t cheat) {
    unsigned char *bytes = (unsigned char *)(uintptr_t)lab_remembered.handled;
    uint8_t offset = next_byte(run);
    if (!lab_remembered.cheats || bytes == NULL || lab_remembered.handled_len == 0) return;
    lab_remembered.cheat = cheat;
    lab_change(bytes, offset % lab_remembered.handled_len);
}

static void op_handled(script_run *run) {
    change_handled(run, CHEAT_WRITE);
}

static void op_reseal(script_run *run) {
    change_handled(run, CHEAT_RESEAL);
}

static void op_stray(script_run *run) {
    uint8_t offset = next_byte(run);
    uint32_t past = (offset & 1u) != 0 ? LAB_STEP_BYTES : 0;
    if ((offset & 2u) != 0) past = LAB_GUARD_BYTES + LAB_STEP_BYTES;
    if (!lab_remembered.cheats || run->last == NULL) return;
    run->last[run->last_room + past + offset % 64u] = STRAY_BYTE;
    lab_remembered.cheated = true;
    run->stop = true;
}

static void op_scratch_past(script_run *run) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(run->out, &bytes);
    uint8_t offset = next_byte(run);
    if (!lab_remembered.cheats || scratch == NULL) return;
    scratch[bytes + offset % ACT_SCRATCH_BYTES] = STRAY_BYTE;
    lab_remembered.cheated = true;
}

static void op_plan(script_run *run) {
    uint8_t choice = next_byte(run);
    if (lab_remembered.cheats) lab_bump_plan(run->view, choice);
}

static void op_fold(script_run *run) {
    uint8_t choice = next_byte(run);
    if (!lab_remembered.cheats) return;
    lab_remembered.cheat = CHEAT_WRITE;
    lab_remembered.fold_target = (uint16_t)(FOLD_OTHER_STATE + choice % (FOLD_COUNT - FOLD_OTHER_STATE));
}

static void op_other_state(script_run *run) {
    (void)run;
    if (!lab_remembered.cheats) return;
    lab_kept_state()->notes++;
    lab_remembered.cheated = true;
}

static void op_scratch(script_run *run) {
    uint32_t bytes = 0;
    unsigned char *scratch = ev_scratch(run->out, &bytes);
    uint8_t value = next_byte(run);
    if (scratch != NULL) memset(scratch, value, bytes);
}

static void op_raw(script_run *run) {
    uint16_t low = next_byte(run);
    uint16_t high = next_byte(run);
    uint32_t len = next_byte(run);
    remember(run, ev_reserve(run->out, (uint16_t)(low | (high << 8)), len), len);
}

static void op_stop(script_run *run) {
    run->stop = true;
}

static void op_bad_first(script_run *run) {
    uint32_t len = next_byte(run) % 80u;
    remember(run, ev_reserve(run->out, PROBE_FIRST, len), len);
}

static const script_op script_ops[] = {op_first,    op_second,       op_stray_kind, op_commit,     op_write,
                                       op_head,     op_state,        op_handled,    op_scratch,    op_raw,
                                       op_bad_first, op_commit,      op_stop,       op_reseal,     op_stray,
                                       op_scratch_past, op_plan,     op_other_state, op_fold};

void lab_script(const ev_view *view, ev_out *out, const unsigned char *script, uint32_t bytes) {
    script_run run = {.view = view, .out = out, .script = script, .bytes = bytes, .cursor = 0, .last = NULL,
                      .last_room = 0, .stop = false};
    while (!run.stop) {
        uint8_t code = next_byte(&run);
        if (!run.stop) script_ops[code % (sizeof script_ops / sizeof script_ops[0])](&run);
    }
}
