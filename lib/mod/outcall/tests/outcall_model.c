#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_bench.h"
#include "lib/mod/outcall/tests/outcall_codec.h"
#include "lib/mod/outcall/tests/outcall_model.h"

static const char model_tail[] = "GETservice.invalid";
enum { MODEL_TAIL_BYTES = 18, MODEL_SECOND = 1000000 };

typedef struct model_run {
    outcall_model *model;
    bool live;
    uint8_t reserved[7];
    ev_head input;
} model_run;

static outcall_model_book saved;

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

static uint32_t after(uint32_t left, uint8_t fresh, uint32_t missed) {
    uint64_t passed = (uint64_t)missed + 1u;
    if (fresh != 0u) return left;
    return (uint64_t)left <= passed ? 0u : left - (uint32_t)passed;
}

static bool in_air(const outcall_slot *slot) {
    return slot->phase == OUTCALL_PHASE_FLYING && slot->repeat == 0u;
}

static bool may_leave(const outcall_slot *slot) {
    return slot->phase == OUTCALL_PHASE_QUEUED || (slot->phase == OUTCALL_PHASE_FLYING && slot->repeat != 0u);
}

static uint32_t take_id(outcall_model_book *book) {
    if (book->want_count >= OUTCALL_MODEL_WANTS) {
        book->broken++;
        return OUTCALL_MODEL_WANTS - 1u;
    }
    memset(&book->wants[book->want_count], 0, sizeof book->wants[0]);
    return book->want_count++;
}

static bool want_taken(const outcall_calls *calls, const outcall_want *want) {
    return want->service >= 1u && want->service <= OUTCALL_QUEUE_SERVICES && calls->count < OUTCALL_QUEUE_SLOTS;
}

static void remove_at(outcall_model_book *book, uint32_t index) {
    uint32_t count = slots_used(&book->calls);
    for (uint32_t place = index; place + 1u < count; place++) {
        book->calls.slots[place] = book->calls.slots[place + 1u];
        book->ids[place] = book->ids[place + 1u];
    }
    memset(&book->calls.slots[count - 1u], 0, sizeof book->calls.slots[0]);
    book->ids[count - 1u] = 0;
    book->calls.count = count - 1u;
}

static bool flying_at(const outcall_calls *calls, uint64_t go_seq, uint32_t *index) {
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        if (in_air(&calls->slots[place]) && calls->slots[place].go_seq == go_seq) {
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

static uint32_t capped(uint32_t seconds) {
    return seconds > 3600u ? 3600u : seconds;
}

static uint32_t effective_ms(uint32_t asked) {
    if (asked == 0u) return 10000u;
    return asked > 15000u ? 15000u : asked;
}

static uint32_t lost_for(uint32_t budget_ms) {
    uint32_t used = effective_ms(budget_ms);
    uint32_t total = 5u + used / 1000u + (used % 1000u != 0u ? 1u : 0u) + 15u;
    return total > 35u ? 35u : total;
}

static void fold_want(model_run *run, const unsigned char *payload) {
    outcall_model_book *book = &run->model->book;
    outcall_want want;
    memcpy(&want, payload, sizeof want);
    if (!want_taken(&book->calls, &want)) {
        bump(&book->calls.refused);
        return;
    }
    memset(&book->calls.slots[book->calls.count], 0, sizeof book->calls.slots[0]);
    book->calls.slots[book->calls.count].want = want;
    book->calls.slots[book->calls.count].phase = OUTCALL_PHASE_QUEUED;
    book->ids[book->calls.count] = take_id(book);
    book->calls.count++;
}

static void fold_go(model_run *run, const ev_head *head, const unsigned char *payload) {
    outcall_calls *calls = &run->model->book.calls;
    outcall_go sent;
    memcpy(&sent, payload, sizeof sent);
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        outcall_slot *slot = &calls->slots[place];
        if (!may_leave(slot) || slot->want.service != sent.service || slot->want.call != sent.call) continue;
        slot->phase = OUTCALL_PHASE_FLYING;
        slot->go_seq = head->seq;
        if (slot->attempts != UINT8_MAX) slot->attempts++;
        slot->lost_left_s = lost_for(sent.budget_ms);
        slot->hold_s = 0;
        slot->repeat = 0;
        slot->fresh = 1;
        return;
    }
    bump(&calls->strays);
}

static void fold_result(model_run *run, const unsigned char *payload) {
    outcall_calls *calls = &run->model->book.calls;
    outcall_result result;
    uint32_t index = 0;
    memcpy(&result, payload, sizeof result);
    if (!flying_at(calls, result.go_seq, &index)) {
        bump(&calls->strays);
        return;
    }
    if (!again(&calls->slots[index], &result)) return;
    calls->slots[index].repeat = 1;
    calls->slots[index].hold_s = capped(result.retry_after_s);
    calls->slots[index].fresh = 1;
}

static bool closes(const outcall_slot *slot, const outcall_done *done) {
    uint8_t shown = slot->attempts > 8u ? 8u : slot->attempts;
    if (slot->phase != OUTCALL_PHASE_FLYING || done->attempts == 0u || shown != done->attempts) return false;
    return slot->want.call == done->call && slot->want.service == done->service &&
           slot->want.operation == done->operation;
}

static void hold_service(outcall_calls *calls, const outcall_done *done) {
    outcall_service *hold;
    if (done->service < 1u || done->service > OUTCALL_QUEUE_SERVICES) return;
    hold = &calls->services[done->service - 1u];
    if (capped(done->retry_after_s) <= hold->hold_left_s) return;
    hold->hold_left_s = capped(done->retry_after_s);
    hold->fresh = 1;
}

static void fold_done(model_run *run, const unsigned char *payload) {
    outcall_model_book *book = &run->model->book;
    outcall_done done;
    uint32_t place = 0;
    memcpy(&done, payload, sizeof done);
    while (place < slots_used(&book->calls) && !closes(&book->calls.slots[place], &done)) place++;
    if (place < slots_used(&book->calls)) {
        outcall_model_want *want = &book->wants[book->ids[place]];
        if (want->dones != 0u) book->broken++;
        want->dones++;
        if (done.outcome == OUTCALL_OUTCOME_UNKNOWN || done.outcome == OUTCALL_OUTCOME_LOST) want->unsure = 1;
        remove_at(book, place);
    } else if (run->live && done.attempts != 0u) {
        book->broken++;
    }
    hold_service(&book->calls, &done);
}

static void fold_tick(model_run *run, const unsigned char *payload) {
    outcall_calls *calls = &run->model->book.calls;
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        outcall_slot *slot = &calls->slots[place];
        if (slot->phase != OUTCALL_PHASE_FLYING) continue;
        if (slot->repeat != 0u) slot->hold_s = after(slot->hold_s, slot->fresh, tick.missed);
        else slot->lost_left_s = after(slot->lost_left_s, slot->fresh, tick.missed);
        slot->fresh = 0;
    }
    for (uint32_t place = 0; place < OUTCALL_QUEUE_SERVICES; place++) {
        outcall_service *hold = &calls->services[place];
        hold->hold_left_s = after(hold->hold_left_s, hold->fresh, tick.missed);
        hold->fresh = 0;
    }
    calls->wake_s = 0;
}

static void fold_stored(model_run *run, const unsigned char *payload) {
    outcall_blobs *blobs = &run->model->book.blobs;
    io_blob_stored stored;
    memcpy(&stored, payload, sizeof stored);
    if (blobs->system == 0u || stored.system != blobs->system || stored.source != 1u || stored.outcome > 4u) return;
    bump(&blobs->by_outcome[stored.outcome]);
}

static void fold_started(model_run *run, const unsigned char *payload) {
    outcall_calls *calls = &run->model->book.calls;
    memcpy(&calls->starts, payload, sizeof(uint64_t));
    calls->wake_s = 0;
    for (uint32_t place = 0; place < OUTCALL_QUEUE_SERVICES; place++) {
        calls->services[place].hold_left_s = 0;
        calls->services[place].fresh = 0;
    }
}

static void fold_any(model_run *run, const ev_head *head, const unsigned char *payload) {
    if (head->kind == OUTCALL_BENCH_WANT) fold_want(run, payload);
    else if (head->kind == OUTCALL_BENCH_GO) fold_go(run, head, payload);
    else if (head->kind == OUTCALL_BENCH_RESULT) fold_result(run, payload);
    else if (head->kind == OUTCALL_BENCH_DONE) fold_done(run, payload);
    else if (head->kind == OUTCALL_BENCH_TICK) fold_tick(run, payload);
    else if (head->kind == OUTCALL_BENCH_STORED) fold_stored(run, payload);
    else if (head->kind == EV_KIND_STARTED) fold_started(run, payload);
    else if (head->kind == OUTCALL_BENCH_WAKE) run->model->book.calls.wake_s = outcall_model_folded(run->model->book.calls.wake_s, payload);
}

void outcall_model_reset(outcall_model *model) {
    memset(model, 0, sizeof *model);
    model->book.blobs.system = OUTCALL_BENCH_SYSTEM;
}

void outcall_model_fold(outcall_model *model, const ev_head *head, const unsigned char *payload) {
    model_run run = {.model = model, .live = false, .input = *head};
    fold_any(&run, head, payload);
}

static void *emit(model_run *run, uint16_t kind, uint32_t len, uint64_t cause) {
    outcall_model *model = run->model;
    outcall_model_record *record;
    if (model->record_count >= OUTCALL_MODEL_RECORDS || len > OUTCALL_MODEL_RECORD_BYTES) {
        model->book.broken++;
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

static void emit_done(model_run *run, const outcall_done *done, uint64_t cause) {
    void *place = emit(run, OUTCALL_BENCH_DONE, sizeof *done, cause);
    if (place != NULL) memcpy(place, done, sizeof *done);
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
    uint32_t number;
    memcpy(&want, payload, sizeof want);
    if (want_taken(&run->model->book.calls, &want)) return;
    memset(&done, 0, sizeof done);
    done.call = want.call;
    done.service = want.service;
    done.operation = want.operation;
    done.outcome = OUTCALL_OUTCOME_LIMITED;
    emit_done(run, &done, cause);
    number = take_id(&run->model->book);
    run->model->book.wants[number].dones = 1;
}

static void on_result(model_run *run, const unsigned char *payload, uint64_t cause) {
    const outcall_calls *calls = &run->model->book.calls;
    outcall_result result;
    outcall_done done;
    uint32_t index = 0;
    memcpy(&result, payload, sizeof result);
    if (!flying_at(calls, result.go_seq, &index) || again(&calls->slots[index], &result)) return;
    done = done_for(&calls->slots[index], result.outcome > 10u ? (uint8_t)OUTCALL_OUTCOME_UNKNOWN : result.outcome);
    done.retry_after_s = capped(result.retry_after_s);
    done.commands = result.commands;
    done.http_status = result.http_status > 599u ? 0u : result.http_status;
    memcpy(done.done_arg, result.done_arg, sizeof done.done_arg);
    emit_done(run, &done, cause);
}

static bool slot_waits(const outcall_slot *slot, uint32_t missed) {
    return slot->repeat != 0u && after(slot->hold_s, slot->fresh, missed) != 0u;
}

static bool pick(const outcall_calls *calls, uint16_t service, uint32_t missed, uint32_t *index) {
    const outcall_service *hold = &calls->services[service - 1u];
    bool found = false;
    if (after(hold->hold_left_s, hold->fresh, missed) != 0u) return false;
    for (uint32_t place = slots_used(calls); place > 0u; place--) {
        const outcall_slot *slot = &calls->slots[place - 1u];
        if (slot->want.service != service) continue;
        if (in_air(slot)) return false;
        if (may_leave(slot)) {
            *index = place - 1u;
            found = true;
        }
    }
    return found && !slot_waits(&calls->slots[*index], missed);
}

static void send(model_run *run, uint32_t index, int64_t now, uint64_t cause) {
    outcall_model_book *book = &run->model->book;
    const outcall_slot *slot = &book->calls.slots[index];
    outcall_go sent;
    void *place = emit(run, OUTCALL_BENCH_GO, sizeof sent, cause);
    memset(&sent, 0, sizeof sent);
    sent.starts = book->calls.starts;
    sent.call = slot->want.call;
    sent.service = slot->want.service;
    sent.operation = slot->want.operation;
    sent.budget_ms = effective_ms(slot->want.budget_ms);
    sent.attempt = slot->attempts >= 8u ? 8u : (uint8_t)(slot->attempts + 1u);
    sent.start_by_us = plus(now, 5 * MODEL_SECOND);
    sent.deadline_us = plus(sent.start_by_us, (int64_t)sent.budget_ms * 1000);
    memcpy(sent.arg, slot->want.arg, sizeof sent.arg);
    if (place != NULL) memcpy(place, &sent, sizeof sent);
    if (book->wants[book->ids[index]].unsure != 0u) book->broken++;
    book->wants[book->ids[index]].gos++;
}

static void on_tick(model_run *run, const ev_head *head, const unsigned char *payload) {
    const outcall_calls *calls = &run->model->book.calls;
    clock_tick tick;
    memcpy(&tick, payload, sizeof tick);
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        const outcall_slot *slot = &calls->slots[place];
        if (!in_air(slot) || after(slot->lost_left_s, slot->fresh, tick.missed) != 0u) continue;
        outcall_done done = done_for(slot, OUTCALL_OUTCOME_LOST);
        emit_done(run, &done, head->seq);
    }
    if (head->time_us == INT64_MIN) return;
    for (uint16_t service = 1; service <= OUTCALL_QUEUE_SERVICES; service++) {
        uint32_t index = 0;
        if (pick(calls, service, tick.missed, &index)) send(run, index, head->time_us, head->seq);
    }
}

static void on_started(model_run *run, uint64_t cause) {
    const outcall_calls *calls = &run->model->book.calls;
    for (uint32_t place = 0; place < slots_used(calls); place++) {
        if (!in_air(&calls->slots[place])) continue;
        outcall_done done = done_for(&calls->slots[place], OUTCALL_OUTCOME_UNKNOWN);
        emit_done(run, &done, cause);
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

static bool queue_kind(uint16_t kind) {
    return kind == OUTCALL_BENCH_WANT || kind == OUTCALL_BENCH_RESULT || kind == OUTCALL_BENCH_TICK ||
           kind == EV_KIND_STARTED;
}

static void handle(model_run *run, const ev_head *head, const unsigned char *payload) {
    uint32_t first = run->model->record_count;
    if (head->kind == OUTCALL_BENCH_WANT) on_want(run, payload, head->seq);
    else if (head->kind == OUTCALL_BENCH_RESULT) on_result(run, payload, head->seq);
    else if (head->kind == OUTCALL_BENCH_TICK) on_tick(run, head, payload);
    else if (head->kind == EV_KIND_STARTED) on_started(run, head->seq);
    else if (head->kind == OUTCALL_BENCH_GO) codec_go(run, head, payload);
    else if (head->kind == OUTCALL_BENCH_ANSWERED) codec_answered(run, head, payload);
    if (queue_kind(head->kind)) outcall_model_post_wake(run->model, head, payload, first);
}

static bool refused_kind(const outcall_model *model, uint16_t kind) {
    if (kind == OUTCALL_BENCH_GO) return (model->refusing & OUTCALL_REFUSE_GO) != 0u;
    return kind == OUTCALL_BENCH_DONE && (model->refusing & OUTCALL_REFUSE_DONE) != 0u;
}

static void refuse(outcall_model *model, const ev_head *input) {
    static model_run run;
    run = (model_run){.model = model, .live = false, .input = *input};
    model->book = saved;
    model->refused = true;
    model->record_count = 1;
    fold_any(&run, input, model->records[0].payload);
}

void outcall_model_step(outcall_model *model, const ev_head *input, const unsigned char *payload) {
    model_run run = {.model = model, .live = true, .input = *input};
    saved = model->book;
    model->refused = false;
    model->record_count = 1;
    memset(&model->records[0], 0, sizeof model->records[0]);
    model->records[0].head = *input;
    memcpy(model->records[0].payload, payload, input->len <= OUTCALL_MODEL_RECORD_BYTES ? input->len : 0u);
    for (uint32_t index = 0; index < model->record_count; index++) {
        const outcall_model_record *record = &model->records[index];
        if (refused_kind(model, record->head.kind)) {
            refuse(model, input);
            return;
        }
        handle(&run, &record->head, record->payload);
        fold_any(&run, &record->head, record->payload);
    }
}

bool outcall_model_settled(const outcall_model *model) {
    const outcall_model_book *book = &model->book;
    uint32_t count = slots_used(&book->calls);
    if (book->broken != 0u) return false;
    for (uint32_t number = 0; number < book->want_count; number++) {
        bool present = false;
        for (uint32_t place = 0; place < count; place++) present = present || book->ids[place] == number;
        if (present ? book->wants[number].dones != 0u : book->wants[number].dones != 1u) return false;
    }
    return true;
}

bool outcall_model_answered(const outcall_model *model) {
    return model->book.calls.count == 0u && outcall_model_settled(model);
}
