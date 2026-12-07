#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/tests/pair.h"
#include "lib/rt/rawfile/rawfile.h"

pair_knobs pair_knob;

static void emit_note(ev_out *out, uint16_t kind, uint64_t value) {
    pair_note note = {.value = value};
    unsigned char *bytes = ev_reserve(out, kind, sizeof note);
    if (bytes == NULL) return;
    memcpy(bytes, &note, sizeof note);
    ev_commit(out);
}

static void refuse(ev_out *out) {
    (void)ev_reserve(out, DESK_ASK, sizeof(desk_ask));
}

static void remember(const unsigned char *payload, uint32_t len) {
    pair_knob.last_record = payload - RAWFILE_EVENT_HEAD_AT - EV_HEAD_BYTES;
    pair_knob.last_size = rawfile_event_bytes(RAWFILE_EVENT, len);
}

static void cheat(uint16_t how) {
    unsigned char *record = (unsigned char *)(uintptr_t)pair_knob.last_record;
    if (how == CHEAT_STATE && pair_knob.state_target != NULL) *pair_knob.state_target ^= STATE_FLIP;
    if (how == CHEAT_NONE || how == CHEAT_STATE || record == NULL) return;
    record[RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES] ^= 0x01;
    if (how == CHEAT_RESEAL) (void)rawfile_seal(record, pair_knob.last_size);
}

static void blob_reply(const ev_view *view, const desk_ask *ask, ev_out *out) {
    uint32_t tail_bytes = 0;
    uint32_t blob_bytes = 0;
    const unsigned char *tail = ev_view_tail(view, &tail_bytes);
    if (tail_bytes >= EV_BLOB_HASH_BYTES) (void)ev_view_blob(view, tail, &blob_bytes);
    emit_note(out, DESK_REPLY, ask->value * 1000u + blob_bytes);
}

static void clerk_on_ask(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    desk_ask ask;
    memcpy(&ask, payload, sizeof ask);
    if (ask.act == ACT_STRAY) cheat(pair_knob.stray_cheat);
    remember(payload, head->len);
    if (ask.act == ACT_REPLY || ask.act == ACT_STRAY) emit_note(out, DESK_REPLY, ask.value);
    if (ask.act == ACT_ORDER) emit_note(out, DESK_ORDER, ask.value);
    if (ask.act == ACT_EFFECT) emit_note(out, DESK_EFFECT, ask.value);
    if (ask.act == ACT_REFUSE) refuse(out);
    if (ask.act == ACT_BLOB) blob_reply(view, &ask, out);
}

static void clerk_on_done(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pair_note note;
    (void)view;
    (void)head;
    memcpy(&note, payload, sizeof note);
    emit_note(out, DESK_REPLY, note.value);
}

static void clerk_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started started;
    (void)view;
    memcpy(&started, payload, sizeof started);
    remember(payload, head->len);
    if (pair_knob.started_reply) emit_note(out, DESK_REPLY, started.starts);
    if (pair_knob.started_refuse) refuse(out);
}

static void doer_on_order(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    pair_note note;
    (void)view;
    (void)head;
    memcpy(&note, payload, sizeof note);
    if (note.value == REFUSED_VALUE) {
        (void)ev_reserve(out, WORK_JOB, sizeof note);
        return;
    }
    emit_note(out, WORK_DONE, note.value);
}

static void doer_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    (void)out;
    cheat(pair_knob.started_cheat);
}

static void tally_fold(void *state, const ev_head *head, const unsigned char *payload) {
    desk_tally *tally = state;
    pair_note note = {.value = 0};
    if (head->kind != EV_KIND_STARTED && head->kind != EV_KIND_STEP_REFUSED) memcpy(&note, payload, sizeof note);
    if (head->kind == DESK_ASK) tally->asks++;
    if (head->kind == DESK_ASK) tally->ask_sum += note.value;
    if (head->kind == FRONT_DONE) tally->dones++;
    if (head->kind == FRONT_DONE) tally->done_sum += note.value;
    if (head->kind == EV_KIND_STARTED) tally->starts++;
    if (head->kind == EV_KIND_STEP_REFUSED) tally->refusals++;
}

static void sum_fold(void *state, const ev_head *head, const unsigned char *payload) {
    work_sum *sum = state;
    pair_note note = {.value = 0};
    if (head->kind != EV_KIND_STARTED && head->kind != EV_KIND_STEP_REFUSED) memcpy(&note, payload, sizeof note);
    if (head->kind == BACK_ORDER) sum->orders++;
    if (head->kind == BACK_ORDER) sum->order_sum += note.value;
    if (head->kind == WORK_JOB) sum->jobs++;
    if (head->kind == WORK_JOB) sum->job_sum += note.value;
    if (head->kind == EV_KIND_STARTED) sum->starts++;
    if (head->kind == EV_KIND_STEP_REFUSED) sum->refusals++;
}

static void seen_fold(void *state, const ev_head *head, const unsigned char *payload) {
    audit_seen *seen = state;
    pair_note note;
    (void)head;
    memcpy(&note, payload, sizeof note);
    seen->orders++;
    seen->order_sum += note.value;
}

static const ev_emit ask_emits[] = {
    {.kind = DESK_REPLY, .most = 1, .entry = &desk_reply_entry},
    {.kind = DESK_EFFECT, .most = 1, .entry = &desk_effect_entry},
    {.kind = DESK_ORDER, .most = 1, .entry = &desk_order_entry},
};

static const ev_emit reply_emits[] = {{.kind = DESK_REPLY, .most = 1, .entry = &desk_reply_entry}};

static const ev_handler clerk_handlers[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evhost_desk_ask_entry, .handle = clerk_on_ask,
     .emits = ask_emits, .emit_count = 3},
    {.kind = FRONT_DONE, .least = sizeof(pair_note), .entry = &work_done_entry, .handle = clerk_on_done,
     .emits = reply_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = clerk_on_started, .emits = reply_emits, .emit_count = 1},
};

static const ev_fold tally_folds[] = {
    {.kind = DESK_ASK, .least = sizeof(desk_ask), .entry = &evhost_desk_ask_entry, .fold = tally_fold},
    {.kind = FRONT_DONE, .least = sizeof(pair_note), .entry = &work_done_entry, .fold = tally_fold},
    {.kind = DESK_EFFECT, .least = sizeof(pair_note), .entry = &desk_effect_entry, .fold = tally_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = tally_fold},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = tally_fold},
};

static const ev_selector clerk_selectors[] = {
    {.name = "desk.tally", .offset = 0, .bytes = sizeof(desk_tally), .folds = tally_folds, .fold_count = 5},
};

const ev_module desk_clerk_module = {.name = "desk.clerk", .handlers = clerk_handlers, .handler_count = 3,
                                     .selectors = clerk_selectors, .selector_count = 1,
                                     .state_bytes = sizeof(desk_tally), .scratch_bytes = CLERK_SCRATCH_BYTES};

static const ev_emit done_emits[] = {{.kind = WORK_DONE, .most = 1, .entry = &work_done_entry}};

static const ev_handler doer_handlers[] = {
    {.kind = BACK_ORDER, .least = sizeof(pair_note), .entry = &desk_order_entry, .handle = doer_on_order,
     .emits = done_emits, .emit_count = 1},
    {.kind = WORK_JOB, .least = sizeof(pair_note), .entry = &work_job_entry, .handle = doer_on_order,
     .emits = done_emits, .emit_count = 1},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry,
     .handle = doer_on_started},
};

static const ev_fold sum_folds[] = {
    {.kind = BACK_ORDER, .least = sizeof(pair_note), .entry = &desk_order_entry, .fold = sum_fold},
    {.kind = WORK_JOB, .least = sizeof(pair_note), .entry = &work_job_entry, .fold = sum_fold},
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .fold = sum_fold},
    {.kind = EV_KIND_STEP_REFUSED, .least = sizeof(ev_step_refused), .entry = &ev_rt_step_refused_entry,
     .fold = sum_fold},
};

static const ev_selector doer_selectors[] = {
    {.name = "work.sum", .offset = 0, .bytes = sizeof(work_sum), .folds = sum_folds, .fold_count = 4},
};

const ev_module work_doer_module = {.name = "work.doer", .handlers = doer_handlers, .handler_count = 3,
                                    .selectors = doer_selectors, .selector_count = 1,
                                    .state_bytes = sizeof(work_sum)};

static const ev_fold seen_folds[] = {
    {.kind = AUDIT_ORDER, .least = sizeof(pair_note), .entry = &desk_order_entry, .fold = seen_fold},
};

static const ev_selector keeper_selectors[] = {
    {.name = "log.seen", .offset = 0, .bytes = sizeof(audit_seen), .folds = seen_folds, .fold_count = 1},
};

const ev_module log_keeper_module = {.name = "log.keeper", .selectors = keeper_selectors, .selector_count = 1,
                                     .state_bytes = sizeof(audit_seen)};
