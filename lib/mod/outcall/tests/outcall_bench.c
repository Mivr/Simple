#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/mod/outcall/tests/outcall_bench.h"
#include "lib/mod/outcall/tests/outcall_codec.h"

enum { BENCH_AREA_BYTES = 32768, BENCH_JOURNAL_BYTES = 1048576, BENCH_STEP_BYTES = 32768 };

const int64_t outcall_bench_t0 = 1767225600000000;

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(16) unsigned char bench_scratch[OUTCALL_SCRATCH_BYTES];
static outcall_state bench_queue;
static evtest_kit kit;
static outcall_bench_ledger ledger;

static const ev_entry *const bench_entries[] = {&clock_tick_entry, &outcall_want_entry, &outcall_go_entry,
                                                &outcall_result_entry, &outcall_done_entry, &outcall_request_entry,
                                                &outcall_answered_entry, &io_blob_stored_entry, &clock_wake_entry};
static const ev_catalog *const bench_libraries[] = {&clock_library, &io_library, &outcall_library};
static const outcall_state bench_initial = {.blobs = {.system = OUTCALL_BENCH_SYSTEM}};

static const ev_catalog bench_catalog = {
    .name = "bench.calls", .scope = 1, .entries = bench_entries,
    .entry_count = sizeof bench_entries / sizeof bench_entries[0], .libraries = bench_libraries,
    .library_count = sizeof bench_libraries / sizeof bench_libraries[0]};

static const ev_instance bench_instances[] = {
    {.module = &outcall_module, .state = &bench_queue, .initial = &bench_initial, .state_bytes = sizeof bench_queue},
    {.module = &outcall_codec_module},
    {.module = &outcall_refuser_module},
};

static const ev_subsystem bench_subsystem = {
    .name = "calls", .catalog = &bench_catalog, .instances = bench_instances,
    .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {.kind = OUTCALL_BENCH_TICK, .entry = &clock_tick_entry},
    {.kind = OUTCALL_BENCH_WANT, .entry = &outcall_want_entry},
    {.kind = OUTCALL_BENCH_RESULT, .entry = &outcall_result_entry},
    {.kind = OUTCALL_BENCH_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = OUTCALL_BENCH_STORED, .entry = &io_blob_stored_entry},
};

static bool handled_time_known = true;

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = outcall_need(&bench_queue.calls, handled_time_known ? 0 : INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    (void)context;
    (void)time_known;
    return judged;
}

static void note_time(uint16_t kind, int64_t time_us) {
    if (kind != OUTCALL_BENCH_STORED) handled_time_known = time_us != INT64_MIN;
}

static const evtest_need_config bench_need_config = {
    .need = bench_need, .wake_selector = "outcall.calls", .wake_offset = offsetof(outcall_calls, wake_s),
    .tick_kind = OUTCALL_BENCH_TICK, .wake_kind = OUTCALL_BENCH_WAKE};

bool outcall_bench_open(void) {
    handled_time_known = true;
    evtest_config config = {.system_name = "bench", .subsystem = &bench_subsystem, .module = "outcall.queue",
                            .area = bench_area, .area_bytes = sizeof bench_area, .scratch = bench_scratch,
                            .scratch_bytes = sizeof bench_scratch};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .need = &bench_need_config};
    memset(&ledger, 0, sizeof ledger);
    outcall_codec_refuse(0);
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool outcall_bench_reset(void) {
    handled_time_known = true;
    memset(&ledger, 0, sizeof ledger);
    outcall_codec_refuse(0);
    if (evtest_kit_spoiled(&kit)) return outcall_bench_open();
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *outcall_bench_kit(void) {
    return &kit;
}

const outcall_calls *outcall_bench_calls(void) {
    return evtest_state(&kit.bench, "outcall.calls", NULL);
}

const outcall_blobs *outcall_bench_blobs(void) {
    return evtest_state(&kit.bench, "outcall.blobs", NULL);
}

const outcall_bench_ledger *outcall_bench_book(void) {
    return &ledger;
}

static outcall_bench_want_line *line_of(uint32_t call, uint16_t service) {
    for (uint32_t index = 0; index < ledger.count; index++) {
        if (ledger.lines[index].call == call && ledger.lines[index].service == service) return &ledger.lines[index];
    }
    return NULL;
}

static outcall_bench_want_line *line_of_go(uint64_t go_seq) {
    for (uint32_t index = 0; index < ledger.count; index++) {
        if (ledger.lines[index].gos > 0u && ledger.lines[index].last_go_seq == go_seq) return &ledger.lines[index];
    }
    return NULL;
}

static void note_want(const outcall_want *want) {
    outcall_bench_want_line *line = line_of(want->call, want->service);
    if (line != NULL || ledger.count >= OUTCALL_BENCH_LEDGER) return;
    line = &ledger.lines[ledger.count++];
    memset(line, 0, sizeof *line);
    line->call = want->call;
    line->service = want->service;
}

static void note_go(const ev_head *head, const unsigned char *payload, uint16_t input_kind, uint64_t input_seq) {
    outcall_go sent;
    outcall_bench_want_line *line;
    memcpy(&sent, payload, sizeof sent);
    if (input_kind != OUTCALL_BENCH_TICK || head->cause != input_seq) ledger.go_not_from_tick++;
    line = line_of(sent.call, sent.service);
    if (line == NULL) return;
    if (line->ended_unsure != 0u) ledger.go_after_unsure++;
    line->gos++;
    line->last_go_seq = head->seq;
}

static void note_request(const unsigned char *payload) {
    outcall_request request;
    outcall_bench_want_line *line;
    memcpy(&request, payload, sizeof request);
    line = line_of_go(request.go_seq);
    if (line == NULL) return;
    if (line->ended_unsure != 0u) ledger.request_after_unsure++;
    line->requests++;
}

static void note_done(const unsigned char *payload) {
    outcall_done done;
    outcall_bench_want_line *line;
    memcpy(&done, payload, sizeof done);
    line = line_of(done.call, done.service);
    if (line == NULL) {
        ledger.done_unasked++;
        return;
    }
    if (line->dones > 0u) ledger.done_twice++;
    line->dones++;
    line->last_outcome = done.outcome;
    if (done.outcome == OUTCALL_OUTCOME_UNKNOWN || done.outcome == OUTCALL_OUTCOME_LOST) line->ended_unsure = 1u;
}

static void note_outputs(uint16_t input_kind, uint64_t input_seq) {
    uint32_t count = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&kit.bench, index, &head, &payload)) return;
        if (head.kind == OUTCALL_BENCH_GO) note_go(&head, payload, input_kind, input_seq);
        else if (head.kind == OUTCALL_BENCH_REQUEST) note_request(payload);
        else if (head.kind == OUTCALL_BENCH_DONE) note_done(payload);
    }
}

static evtest_rc step_event(const evtest_event *event) {
    uint64_t input_seq = evtest_next_seq(&kit.bench);
    evtest_rc stepped;
    note_time(event->kind, event->time_us);
    stepped = evtest_kit_step(&kit, event);
    if (stepped == EVTEST_OK) note_outputs(event->kind, input_seq);
    return stepped;
}

static evtest_rc step(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = false};
    return step_event(&event);
}

evtest_rc outcall_bench_step(const evtest_event *event) {
    if (event->kind == OUTCALL_BENCH_WANT && event->len >= sizeof(outcall_want)) note_want(event->payload);
    return step_event(event);
}

evtest_rc outcall_bench_step_stored(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = true};
    return outcall_bench_step(&event);
}

outcall_answered outcall_bench_answered_of(uint64_t go_seq, uint8_t outcome, uint16_t status) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.outcome = outcome;
    answered.status = status;
    answered.exchanged = 1;
    return answered;
}

uint64_t outcall_bench_send(uint32_t call, uint16_t service, int64_t time_us) {
    outcall_want want = outcall_bench_want_of(call, service, 0, 1);
    if (outcall_bench_step_want(&want, time_us) != EVTEST_OK) return 0;
    if (outcall_bench_tick(time_us, 0) != EVTEST_OK) return 0;
    return outcall_bench_go_seq(call);
}

outcall_go outcall_bench_go_at(uint32_t nth) {
    outcall_go sent;
    memset(&sent, 0, sizeof sent);
    if (!outcall_bench_nth(OUTCALL_BENCH_GO, nth, &sent, sizeof sent)) memset(&sent, 0, sizeof sent);
    return sent;
}

outcall_done outcall_bench_done_at(uint32_t nth) {
    outcall_done done;
    memset(&done, 0, sizeof done);
    if (!outcall_bench_nth(OUTCALL_BENCH_DONE, nth, &done, sizeof done)) memset(&done, 0, sizeof done);
    return done;
}

outcall_want outcall_bench_want_of(uint32_t call, uint16_t service, uint32_t budget_ms, uint8_t attempts_max) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = call;
    want.service = service;
    want.operation = (uint16_t)(call % 7u + 1u);
    want.budget_ms = budget_ms;
    want.attempts_max = attempts_max;
    for (uint32_t index = 0; index < OUTCALL_ARG_BYTES; index++) want.arg[index] = (uint8_t)(call + index);
    return want;
}

evtest_rc outcall_bench_step_want(const outcall_want *want, int64_t time_us) {
    note_want(want);
    return step(OUTCALL_BENCH_WANT, want, sizeof *want, time_us);
}

evtest_rc outcall_bench_want(uint32_t call, uint16_t service) {
    outcall_want want = outcall_bench_want_of(call, service, 0, 1);
    return outcall_bench_step_want(&want, outcall_bench_t0);
}

evtest_rc outcall_bench_tick(int64_t time_us, uint32_t missed) {
    clock_tick tick = {.missed = missed, .reserved = 0};
    return step(OUTCALL_BENCH_TICK, &tick, sizeof tick, time_us);
}

evtest_rc outcall_bench_result(const outcall_result *result, int64_t time_us) {
    return step(OUTCALL_BENCH_RESULT, result, sizeof *result, time_us);
}

evtest_rc outcall_bench_answered(const outcall_answered *answered, int64_t time_us) {
    return step(OUTCALL_BENCH_ANSWERED, answered, sizeof *answered, time_us);
}

evtest_rc outcall_bench_stored(const io_blob_stored *stored, int64_t time_us) {
    return step(OUTCALL_BENCH_STORED, stored, sizeof *stored, time_us);
}

io_blob_stored outcall_bench_stored_of(uint16_t system, uint8_t source, uint8_t outcome) {
    io_blob_stored stored;
    memset(&stored, 0, sizeof stored);
    stored.stream = 1;
    stored.bytes = 70000;
    stored.system = system;
    stored.source = source;
    stored.outcome = outcome;
    return stored;
}

evtest_rc outcall_bench_start(uint64_t starts, int64_t time_us) {
    uint64_t input_seq = evtest_next_seq(&kit.bench);
    evtest_rc started;
    note_time(EV_KIND_STARTED, time_us);
    started = evtest_kit_start(&kit, starts, time_us);
    if (started == EVTEST_OK) note_outputs(EV_KIND_STARTED, input_seq);
    return started;
}

evtest_rc outcall_bench_fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = time_us, .stored = true};
    uint64_t seq = evtest_next_seq(&kit.bench);
    evtest_rc folded;
    outcall_go sent;
    if (kind == OUTCALL_BENCH_WANT && length >= sizeof(outcall_want)) note_want(payload);
    folded = evtest_kit_fold(&kit, &event);
    if (folded != EVTEST_OK || kind != OUTCALL_BENCH_GO || length < sizeof sent) return folded;
    memcpy(&sent, payload, sizeof sent);
    if (line_of(sent.call, sent.service) != NULL) line_of(sent.call, sent.service)->last_go_seq = seq;
    return folded;
}

uint32_t outcall_bench_count(uint16_t kind) {
    uint32_t count = evtest_output_count(&kit.bench);
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        if (evtest_output(&kit.bench, index, &head, NULL) && head.kind == kind) found++;
    }
    return found;
}

bool outcall_bench_nth(uint16_t kind, uint32_t nth, void *payload, uint32_t length) {
    uint32_t count = evtest_output_count(&kit.bench);
    uint32_t seen = 0;
    for (uint32_t index = 0; index < count; index++) {
        const unsigned char *bytes = NULL;
        ev_head head;
        if (!evtest_output(&kit.bench, index, &head, &bytes) || head.kind != kind) continue;
        if (seen++ != nth) continue;
        if (head.len < length) return false;
        memcpy(payload, bytes, length);
        return true;
    }
    return false;
}

bool outcall_bench_only_done(const outcall_done *expected) {
    evtest_expect wanted = {.kind = OUTCALL_BENCH_DONE, .len = sizeof *expected, .payload = expected};
    return evtest_only_output(&kit.bench, &wanted);
}

outcall_result outcall_bench_result_of(uint64_t go_seq, uint8_t outcome, uint8_t exchanged, uint16_t status) {
    outcall_result result;
    memset(&result, 0, sizeof result);
    result.go_seq = go_seq;
    result.outcome = outcome;
    result.exchanged = exchanged;
    result.http_status = status;
    return result;
}

uint64_t outcall_bench_go_seq(uint32_t call) {
    for (uint32_t index = 0; index < ledger.count; index++) {
        if (ledger.lines[index].call == call) return ledger.lines[index].last_go_seq;
    }
    return 0;
}

uint32_t outcall_bench_dones(uint32_t call) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < ledger.count; index++) {
        if (ledger.lines[index].call == call) total += ledger.lines[index].dones;
    }
    return total;
}

uint32_t outcall_bench_gos(uint32_t call) {
    uint32_t total = 0;
    for (uint32_t index = 0; index < ledger.count; index++) {
        if (ledger.lines[index].call == call) total += ledger.lines[index].gos;
    }
    return total;
}

uint32_t outcall_bench_faults(void) {
    return ledger.go_not_from_tick + ledger.go_after_unsure + ledger.request_after_unsure + ledger.done_twice +
           ledger.done_unasked;
}
