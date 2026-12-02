#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_bench.h"
#include "lib/mod/outcall/tests/outcall_codec.h"
#include "lib/mod/outcall/tests/outcall_model.h"

static const char model_tail[] = "GETservice.invalid";
enum { MODEL_TAIL_BYTES = 18, MODEL_SECOND = 1000000 };

typedef struct {
    outcall_model *model;
    bool live;
    uint8_t reserved[7];
    ev_head input;
} model_run;

static int64_t plus(int64_t base, int64_t span) {
    if (base > INT64_MAX - span) return INT64_MAX;
    return base + span;
}

static uint32_t slots_used(const outcall_calls *calls) {
    return calls->count > OUTCALL_QUEUE_SLOTS ? (uint32_t)OUTCALL_QUEUE_SLOTS : calls->count;
}

static void bump(uint32_t *counter) {
    if (*counter != UINT32_MAX) *counter = *counter + 1u;
}

static uint32_t take_id(outcall_model *model) {
    if (model->want_count >= OUTCALL_MODEL_WANTS) {
        model->broken++;
        return OUTCALL_MODEL_WANTS - 1u;
    }
    memset(&model->wants[model->want_count], 0, sizeof model->wants[0]);
    return model->want_count++;
}

static bool want_taken(const outcall_calls *calls, const outcall_want *want) {
    return want->service >= 1u && want->service <= OUTCALL_QUEUE_SERVICES && calls->count < OUTCALL_QUEUE_SLOTS;
}

static void drop(model_run *run, uint32_t index) {
    outcall_model *model = run->model;
    uint32_t count = slots_used(&model->calls);
    outcall_model_want *want = &model->wants[model->ids[index]];
    if (want->dones == 0u && run->live) model->broken++;
    if (want->dones == 0u) want->dones = 1;
    for (uint32_t place = index; place + 1u < count; place++) {
        model->calls.slots[place] = model->calls.slots[place + 1u];
        model->ids[place] = model->ids[place + 1u];
    }
    memset(&model->calls.slots[count - 1u], 0, sizeof model->calls.slots[0]);
    model->ids[count - 1u] = 0;
    model->calls.count = count - 1u;
}

static bool flying_at(const outcall_calls *calls, uint64_t go_seq, uint32_t *index) {
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        if (calls->slots[place].phase == OUTCALL_PHASE_FLYING && calls->slots[place].go_seq == go_seq) {
            *index = place;
            return true;
        }
    }
    return false;
}

static bool again(const outcall_slot *slot, const outcall_result *result) {
    uint8_t allowed = slot->want.attempts_max;
    if (allowed == 0u) allowed = 1;
    if (allowed > 8u) allowed = 8;
    if (result->exchanged != 0u || result->outcome == 0u || result->outcome > 8u) return false;
    return slot->attempts < allowed;
}

static void fold_want(model_run *run, const unsigned char *payload) {
    outcall_model *model = run->model;
    outcall_want want;
    memcpy(&want, payload, sizeof want);
    if (!want_taken(&model->calls, &want)) {
        bump(&model->calls.refused);
        return;
    }
    memset(&model->calls.slots[model->calls.count], 0, sizeof model->calls.slots[0]);
    model->calls.slots[model->calls.count].want = want;
    model->calls.slots[model->calls.count].phase = OUTCALL_PHASE_QUEUED;
    model->ids[model->calls.count] = take_id(model);
    model->calls.count++;
}

static int64_t lost_time(const outcall_go *sent, const ev_head *head) {
    int64_t by_deadline = plus(sent->deadline_us, 15 * MODEL_SECOND);
    int64_t by_go;
    if (head->time_us == INT64_MIN) return by_deadline;
    by_go = plus(head->time_us, 35 * MODEL_SECOND);
    return by_go < by_deadline ? by_go : by_deadline;
}

static void fold_go(model_run *run, const ev_head *head, const unsigned char *payload) {
    outcall_calls *calls = &run->model->calls;
    outcall_go sent;
    memcpy(&sent, payload, sizeof sent);
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        outcall_slot *slot = &calls->slots[place];
        if (slot->phase != OUTCALL_PHASE_QUEUED || slot->want.service != sent.service) continue;
        if (slot->want.call != sent.call) continue;
        slot->phase = OUTCALL_PHASE_FLYING;
        slot->go_seq = head->seq;
        if (slot->attempts != UINT8_MAX) slot->attempts++;
        slot->lost_at_us = lost_time(&sent, head);
        slot->anchored = head->time_us == INT64_MIN ? 0u : 1u;
        return;
    }
    bump(&calls->strays);
}

static void fold_result(model_run *run, const unsigned char *payload) {
    outcall_calls *calls = &run->model->calls;
    outcall_result result;
    uint32_t index = 0;
    uint32_t held;
    memcpy(&result, payload, sizeof result);
    if (!flying_at(calls, result.go_seq, &index)) {
        bump(&calls->strays);
        return;
    }
    held = result.retry_after_s > 3600u ? 3600u : result.retry_after_s;
    if (held > 0u && calls->slots[index].want.service - 1u < OUTCALL_QUEUE_SERVICES) {
        outcall_service *pace = &calls->services[calls->slots[index].want.service - 1u];
        if (held > pace->backoff_pending_s) pace->backoff_pending_s = held;
    }
    if (!again(&calls->slots[index], &result)) {
        drop(run, index);
        return;
    }
    calls->slots[index].phase = OUTCALL_PHASE_QUEUED;
    calls->slots[index].go_seq = 0;
    calls->slots[index].lost_at_us = 0;
    calls->slots[index].anchored = 0;
}

static void pace(outcall_service *service, int64_t now) {
    if (service->backoff_pending_s != 0u) {
        uint32_t held = service->backoff_pending_s > 3600u ? 3600u : service->backoff_pending_s;
        int64_t until = plus(now, (int64_t)held * MODEL_SECOND);
        if (service->backing == 0u || until > service->backoff_until_us) service->backoff_until_us = until;
        service->backing = 1;
        service->backoff_pending_s = 0;
        return;
    }
    if (service->backing != 0u && now >= service->backoff_until_us) {
        service->backing = 0;
        service->backoff_until_us = 0;
    }
}

static void fold_tick(model_run *run, const ev_head *head) {
    outcall_calls *calls = &run->model->calls;
    int64_t now = head->time_us;
    uint32_t place = 0;
    if (now == INT64_MIN) return;
    while (place < slots_used(calls)) {
        outcall_slot *slot = &calls->slots[place];
        if (slot->phase == OUTCALL_PHASE_FLYING && now >= slot->lost_at_us) drop(run, place);
        else place++;
    }
    for (place = 0; place < slots_used(calls); place++) {
        outcall_slot *slot = &calls->slots[place];
        if (slot->phase != OUTCALL_PHASE_FLYING || slot->anchored != 0u) continue;
        if (plus(now, 35 * MODEL_SECOND) < slot->lost_at_us) slot->lost_at_us = plus(now, 35 * MODEL_SECOND);
        slot->anchored = 1;
    }
    for (place = 0; place < OUTCALL_QUEUE_SERVICES; place++) pace(&calls->services[place], now);
}

static void fold_started(model_run *run, const unsigned char *payload) {
    outcall_calls *calls = &run->model->calls;
    uint32_t place = 0;
    memcpy(&calls->starts, payload, sizeof calls->starts);
    while (place < slots_used(calls)) {
        if (calls->slots[place].phase == OUTCALL_PHASE_FLYING) drop(run, place);
        else place++;
    }
}

static void fold_any(model_run *run, const ev_head *head, const unsigned char *payload) {
    if (head->kind == OUTCALL_BENCH_WANT) fold_want(run, payload);
    else if (head->kind == OUTCALL_BENCH_GO) fold_go(run, head, payload);
    else if (head->kind == OUTCALL_BENCH_RESULT) fold_result(run, payload);
    else if (head->kind == OUTCALL_BENCH_TICK) fold_tick(run, head);
    else if (head->kind == EV_KIND_STARTED) fold_started(run, payload);
}

void outcall_model_reset(outcall_model *model) {
    memset(model, 0, sizeof *model);
}

void outcall_model_fold(outcall_model *model, const ev_head *head, const unsigned char *payload) {
    model_run run = {.model = model, .live = false, .input = *head};
    fold_any(&run, head, payload);
}

static void *emit(model_run *run, uint16_t kind, uint32_t len, uint64_t cause) {
    outcall_model *model = run->model;
    outcall_model_record *record;
    if (model->record_count >= OUTCALL_MODEL_RECORDS || len > OUTCALL_MODEL_RECORD_BYTES) {
        model->broken++;
        return NULL;
    }
    record = &model->records[model->record_count];
    memset(record, 0, sizeof *record);
    record->head.len = len;
    record->head.kind = kind;
    record->head.seq = run->input.seq + model->record_count;
    record->head.cause = cause;
    record->head.time_us = run->input.time_us;
    model->record_count++;
    return record->payload;
}

static void emit_done(model_run *run, uint32_t index, const outcall_done *done, uint64_t cause) {
    outcall_model_want *want = &run->model->wants[run->model->ids[index]];
    void *place = emit(run, OUTCALL_BENCH_DONE, sizeof *done, cause);
    if (place != NULL) memcpy(place, done, sizeof *done);
    if (want->dones != 0u) run->model->broken++;
    want->dones++;
    if (done->outcome == OUTCALL_OUTCOME_UNKNOWN || done->outcome == OUTCALL_OUTCOME_LOST) want->unsure = 1;
}

static outcall_done done_for(const outcall_slot *slot, uint8_t outcome) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    done.call = slot->want.call;
    done.service = slot->want.service;
    done.operation = slot->want.operation;
    done.outcome = outcome;
    done.attempts = slot->attempts > 8u ? 8u : slot->attempts;
    return done;
}

static void on_want(model_run *run, const unsigned char *payload, uint64_t cause) {
    outcall_want want;
    outcall_done done;
    void *place;
    uint32_t number;
    memcpy(&want, payload, sizeof want);
    if (want_taken(&run->model->calls, &want)) return;
    memset(&done, 0, sizeof done);
    done.call = want.call;
    done.service = want.service;
    done.operation = want.operation;
    done.outcome = OUTCALL_OUTCOME_LIMITED;
    place = emit(run, OUTCALL_BENCH_DONE, sizeof done, cause);
    if (place != NULL) memcpy(place, &done, sizeof done);
    number = take_id(run->model);
    run->model->wants[number].dones = 1;
}

static void on_result(model_run *run, const unsigned char *payload, uint64_t cause) {
    const outcall_calls *calls = &run->model->calls;
    outcall_result result;
    outcall_done done;
    uint32_t index = 0;
    memcpy(&result, payload, sizeof result);
    if (!flying_at(calls, result.go_seq, &index) || again(&calls->slots[index], &result)) return;
    done = done_for(&calls->slots[index], result.outcome > 10u ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : result.outcome);
    done.retry_after_s = result.retry_after_s > 3600u ? 3600u : result.retry_after_s;
    done.commands = result.commands;
    done.http_status = result.http_status > 599u ? 0u : result.http_status;
    memcpy(done.done_arg, result.done_arg, sizeof done.done_arg);
    emit_done(run, index, &done, cause);
}

static bool may_send(const outcall_calls *calls, uint16_t service, int64_t now, uint32_t *index) {
    const outcall_service *pacing = &calls->services[service - 1u];
    bool found = false;
    if (pacing->backoff_pending_s != 0u || (pacing->backing != 0u && now < pacing->backoff_until_us)) return false;
    for (uint32_t place = slots_used(calls); place > 0u; place--) {
        const outcall_slot *slot = &calls->slots[place - 1u];
        if (slot->want.service != service) continue;
        if (slot->phase == OUTCALL_PHASE_FLYING) return false;
        if (slot->phase == OUTCALL_PHASE_QUEUED) {
            *index = place - 1u;
            found = true;
        }
    }
    return found;
}

static void send(model_run *run, uint32_t index, int64_t now, uint64_t cause) {
    const outcall_slot *slot = &run->model->calls.slots[index];
    outcall_go sent;
    void *place = emit(run, OUTCALL_BENCH_GO, sizeof sent, cause);
    memset(&sent, 0, sizeof sent);
    sent.starts = run->model->calls.starts;
    sent.call = slot->want.call;
    sent.service = slot->want.service;
    sent.operation = slot->want.operation;
    sent.budget_ms = slot->want.budget_ms == 0u ? 10000u : slot->want.budget_ms > 15000u ? 15000u : slot->want.budget_ms;
    sent.attempt = slot->attempts >= 8u ? 8u : (uint8_t)(slot->attempts + 1u);
    sent.start_by_us = now + 5 * MODEL_SECOND;
    sent.deadline_us = sent.start_by_us + (int64_t)sent.budget_ms * 1000;
    memcpy(sent.arg, slot->want.arg, sizeof sent.arg);
    if (place != NULL) memcpy(place, &sent, sizeof sent);
    if (run->model->wants[run->model->ids[index]].unsure != 0u) run->model->broken++;
    run->model->wants[run->model->ids[index]].gos++;
}

static void on_tick(model_run *run, const ev_head *head) {
    const outcall_calls *calls = &run->model->calls;
    int64_t now = head->time_us;
    if (now == INT64_MIN) return;
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (slot->phase != OUTCALL_PHASE_FLYING || now < slot->lost_at_us) continue;
        outcall_done done = done_for(slot, OUTCALL_OUTCOME_LOST);
        emit_done(run, place, &done, head->seq);
    }
    if (now > INT64_MAX - 20 * MODEL_SECOND) return;
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        uint32_t index = 0;
        if (may_send(calls, service, now, &index)) send(run, index, now, head->seq);
    }
}

static void on_started(model_run *run, uint64_t cause) {
    const outcall_calls *calls = &run->model->calls;
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        if (calls->slots[place].phase != OUTCALL_PHASE_FLYING) continue;
        outcall_done done = done_for(&calls->slots[place], OUTCALL_OUTCOME_UNKNOWN);
        emit_done(run, place, &done, cause);
    }
}

static void codec_go(model_run *run, const ev_head *head, const unsigned char *payload) {
    outcall_go sent;
    outcall_request request;
    unsigned char *place = emit(run, OUTCALL_BENCH_REQUEST, (uint32_t)sizeof request + MODEL_TAIL_BYTES, head->seq);
    memcpy(&sent, payload, sizeof sent);
    memset(&request, 0, sizeof request);
    request.starts = sent.starts;
    request.go_seq = head->seq;
    request.start_by_us = sent.start_by_us;
    request.deadline_us = sent.deadline_us;
    request.budget_ms = sent.budget_ms > 15000u ? 15000u : sent.budget_ms;
    request.method_bytes = 3;
    request.host_bytes = 15;
    if (place == NULL) return;
    memcpy(place, &request, sizeof request);
    memcpy(place + sizeof request, model_tail, MODEL_TAIL_BYTES);
}

static void codec_answered(model_run *run, const ev_head *head, const unsigned char *payload) {
    outcall_answered answered;
    outcall_result result;
    void *place = emit(run, OUTCALL_BENCH_RESULT, sizeof result, head->seq);
    memcpy(&answered, payload, sizeof answered);
    memset(&result, 0, sizeof result);
    result.go_seq = answered.go_seq;
    result.retry_after_s = answered.retry_after_s;
    result.http_status = answered.status > 599u ? 0u : answered.status;
    result.outcome = outcall_codec_outcome(answered.outcome, answered.status);
    result.exchanged = answered.exchanged != 0u ? 1u : 0u;
    memcpy(result.done_arg, &answered.body_bytes, sizeof answered.body_bytes);
    if (place != NULL) memcpy(place, &result, sizeof result);
}

static void handle(model_run *run, const ev_head *head, const unsigned char *payload) {
    if (head->kind == OUTCALL_BENCH_WANT) on_want(run, payload, head->seq);
    else if (head->kind == OUTCALL_BENCH_RESULT) on_result(run, payload, head->seq);
    else if (head->kind == OUTCALL_BENCH_TICK) on_tick(run, head);
    else if (head->kind == EV_KIND_STARTED) on_started(run, head->seq);
    else if (head->kind == OUTCALL_BENCH_GO) codec_go(run, head, payload);
    else if (head->kind == OUTCALL_BENCH_ANSWERED) codec_answered(run, head, payload);
}

void outcall_model_step(outcall_model *model, const ev_head *input, const unsigned char *payload) {
    model_run run = {.model = model, .live = true, .input = *input};
    model->record_count = 1;
    memset(&model->records[0], 0, sizeof model->records[0]);
    model->records[0].head = *input;
    memcpy(model->records[0].payload, payload, input->len < OUTCALL_MODEL_RECORD_BYTES ? input->len : 0u);
    for (uint32_t index = 0; index < model->record_count; index++) {
        outcall_model_record record = model->records[index];
        handle(&run, &record.head, record.payload);
        fold_any(&run, &record.head, record.payload);
    }
}

bool outcall_model_settled(const outcall_model *model) {
    uint32_t count = slots_used(&model->calls);
    if (model->broken != 0u) return false;
    for (uint32_t number = 0; number < model->want_count; number++) {
        bool present = false;
        for (uint32_t place = 0; place < count; place++) present = present || model->ids[place] == number;
        if (present ? model->wants[number].dones != 0u : model->wants[number].dones != 1u) return false;
    }
    return true;
}
