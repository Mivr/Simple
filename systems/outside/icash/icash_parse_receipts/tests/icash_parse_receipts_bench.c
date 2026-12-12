#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/outside/icash/icash_parse_receipts/tests/icash_parse_receipts_bench.h"

enum {
    BENCH_AREA_BYTES = 131072,
    BENCH_JOURNAL_BYTES = 8388608,
    BENCH_STEP_BYTES = 131072,
    BENCH_BLOB_BYTES = OUTCALL_ANSWER_MAX,
    BENCH_ANSWER_BYTES = OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX,
    MICROS = 1000000,
    BENCH_BUDGET_MS = OUTCALL_BUDGET_MAX_MS
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_answer[BENCH_ANSWER_BYTES];
static _Alignas(8) unsigned char bench_blob_bytes[BENCH_BLOB_BYTES];
static icash_parse_receipts_scratch bench_scratch;
static icash_parse_receipts_state bench_state;
static icash_parse_receipts_state bench_initial;
static outcall_state bench_queue_state;
static evtest_kit kit;
static int opened_mode;
static bool refusing;
static bool blob_missing;
static uint32_t blob_length;
static uint32_t blob_reads;
static uint32_t blob_reads_step;
static uint32_t blob_reads_most;
static uint8_t blob_number;
static unsigned char blob_hash[OUTCALL_HASH_BYTES];
static int64_t bench_now_s = BENCH_NOW;

static void refuser_on_record(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, ICASH_UNSURE, ICASH_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = ICASH_PARSE_NEXT, .least = sizeof(icash_parse_next), .entry = &icash_parse_next_entry,
     .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "icash.refuser", .handlers = refuser_handlers,
                                         .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0]};

static const ev_instance plain_instances[] = {
    {.module = &icash_parse_receipts_module, .state = &bench_state, .initial = &bench_initial,
     .state_bytes = sizeof bench_state},
    {.module = &refuser_module},
};

static const ev_instance queued_instances[] = {
    {.module = &icash_parse_receipts_module, .state = &bench_state, .initial = &bench_initial,
     .state_bytes = sizeof bench_state},
    {.module = &refuser_module},
    {.module = &outcall_module, .state = &bench_queue_state, .state_bytes = sizeof bench_queue_state},
};

static const ev_subsystem plain_subsystem = {.name = "icash", .catalog = &icash_catalog,
                                             .instances = plain_instances, .instance_count = 2};

static const ev_subsystem queued_subsystem = {.name = "icash", .catalog = &icash_catalog,
                                              .instances = queued_instances, .instance_count = 3};

static const ev_kind_ref bench_inputs[] = {
    {ICASH_CLOCK_TICK, &clock_tick_entry},
    {ICASH_OUTCALL_ANSWERED, &outcall_answered_entry},
    {ICASH_OUTCALL_WANT, &outcall_want_entry},
};

static const unsigned char *bench_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    if (blob_missing || memcmp(hash, blob_hash, sizeof blob_hash) != 0) return NULL;
    blob_reads++;
    blob_reads_step++;
    *bytes = blob_length;
    return bench_blob_bytes;
}

static bool walking(const icash_parse_receipts_walk *walk) {
    return walk->open != 0 && walk->offset <= ICASH_WALK_BYTES_MAX && walk->rows <= ICASH_WALK_BYTES_MAX &&
           walk->phase <= ICASH_WALK_PHASE_MAX;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need walk = {.seconds = walking(&bench_state.receipts.walk) ? 1u : 0u, .data_time = false};
    clockwake_need queue = outcall_need(&bench_queue_state.calls, time_known ? 0 : INT64_MIN);
    clockwake_need need = opened_mode == 2 ? clockwake_least(walk, queue) : walk;
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    (void)context;
    return judged;
}

static const evtest_need_config plain_need = {.need = bench_need, .wake_selector = "icash.receipts",
                                              .wake_offset = offsetof(icash_parse_receipts_receipts, wake_s),
                                              .tick_kind = ICASH_CLOCK_TICK, .wake_kind = ICASH_CLOCK_WAKE,
                                              .posters = 1};

static const evtest_need_config queued_need = {.need = bench_need, .wake_selector = "icash.receipts",
                                               .wake_offset = offsetof(icash_parse_receipts_receipts, wake_s),
                                               .tick_kind = ICASH_CLOCK_TICK, .wake_kind = ICASH_CLOCK_WAKE,
                                               .posters = 2};

static bool open_kit(const ev_subsystem *subsystem) {
    evtest_config config = {.system_name = "outside", .subsystem = subsystem, .foreign = &outside_foreign,
                            .module = "icash.parse_receipts", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob,
                               .need = subsystem == &queued_subsystem ? &queued_need : &plain_need};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void put_ids(uint32_t *ids, uint8_t *count, const uint32_t *from, uint8_t many) {
    for (uint8_t index = 0; index < many; index++) ids[index] = from[index];
    *count = many;
}

icash_parse_receipts_tills bench_default_tills(void) {
    static const uint32_t doors[] = {1, 5}, bars[] = {4}, cashes[] = {1}, cards[] = {3, 7};
    icash_parse_receipts_tills tills;
    memset(&tills, 0, sizeof tills);
    put_ids(tills.door, &tills.door_count, doors, 2);
    put_ids(tills.bar, &tills.bar_count, bars, 1);
    put_ids(tills.cash, &tills.cash_count, cashes, 1);
    put_ids(tills.card, &tills.card_count, cards, 2);
    memcpy(tills.tip[0], "TIP-1", 5);
    memcpy(tills.tip[1], "9001", 4);
    tills.tip_bytes[0] = 5;
    tills.tip_bytes[1] = 4;
    tills.tip_count = 2;
    return tills;
}

void bench_set_tills(const icash_parse_receipts_tills *tills) {
    bench_initial.tills = *tills;
    (void)evtest_kit_refold(&kit);
}

static bool reset_mode(int mode, const ev_subsystem *subsystem) {
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_initial.tills = bench_default_tills();
    refusing = false;
    blob_missing = false;
    blob_reads = 0;
    blob_reads_most = 0;
    bench_now_s = BENCH_NOW;
    receipts_bench_clear();
    if (opened_mode != mode || evtest_kit_spoiled(&kit)) opened_mode = open_kit(subsystem) ? mode : 0;
    if (opened_mode != mode) return false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

bool receipts_bench_reset(void) {
    return reset_mode(1, &plain_subsystem);
}

bool bench_reset_queued(void) {
    return reset_mode(2, &queued_subsystem);
}

evtest_kit *receipts_bench_kit(void) {
    return &kit;
}

const icash_parse_receipts_receipts *bench_receipts(void) {
    return evtest_state(&kit.bench, "icash.receipts", NULL);
}

const outcall_calls *receipts_bench_calls(void) {
    return evtest_state(&kit.bench, "outcall.calls", NULL);
}

void receipts_bench_at(int64_t now_s) {
    bench_now_s = now_s;
}

int64_t receipts_bench_now(void) {
    return bench_now_s;
}

void receipts_bench_refusing(bool enabled) {
    refusing = enabled;
}

void receipts_bench_blob_missing(bool missing) {
    blob_missing = missing;
}

uint32_t receipts_bench_blob_reads(void) {
    return blob_reads;
}

uint32_t receipts_bench_blob_reads_most(void) {
    return blob_reads_most;
}

void receipts_bench_set_blob(const unsigned char *hash, const unsigned char *bytes, uint32_t length) {
    blob_length = length < sizeof bench_blob_bytes ? length : (uint32_t)sizeof bench_blob_bytes;
    memcpy(blob_hash, hash, sizeof blob_hash);
    if (blob_length > 0) memcpy(bench_blob_bytes, bytes, blob_length);
}

static evtest_event event_of(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = bytes, .time_us = bench_now_s * MICROS};
    return event;
}

static evtest_rc step(uint16_t kind, const void *bytes, uint32_t length) {
    evtest_event event = event_of(kind, bytes, length);
    evtest_rc stepped;
    blob_reads_step = 0;
    stepped = evtest_kit_step(&kit, &event);
    if (blob_reads_step > blob_reads_most) blob_reads_most = blob_reads_step;
    if (stepped == EVTEST_OK) bench_keep_outputs();
    return stepped;
}

icash_arg receipts_bench_arg(void) {
    icash_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = BENCH_NOW;
    return arg;
}

uint64_t receipts_bench_go(uint16_t operation, const icash_arg *arg) {
    outcall_go sent;
    uint64_t seq = evtest_next_seq(&kit.bench);
    evtest_event event = event_of(ICASH_OUTCALL_GO, &sent, sizeof sent);
    memset(&sent, 0, sizeof sent);
    sent.starts = 1;
    sent.start_by_us = bench_now_s * MICROS;
    sent.deadline_us = sent.start_by_us + (int64_t)BENCH_BUDGET_MS * 1000;
    sent.call = BENCH_CALL;
    sent.service = BENCH_SERVICE;
    sent.operation = operation;
    sent.budget_ms = BENCH_BUDGET_MS;
    sent.attempt = 1;
    memcpy(sent.arg, arg, sizeof sent.arg);
    return evtest_kit_fold(&kit, &event) == EVTEST_OK ? seq : 0;
}

outcall_answered receipts_bench_answered(uint64_t go_seq) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = go_seq;
    answered.status = 200;
    answered.outcome = ICASH_PARSE_RECEIPTS_DRIVER_ANSWERED;
    answered.exchanged = 1;
    return answered;
}

static uint32_t json_into(unsigned char *target, uint32_t room, const char *json) {
    uint32_t length = (uint32_t)strlen(json);
    if (length > room) length = room;
    for (uint32_t index = 0; index < length; index++) target[index] = json[index] == '\'' ? '"' : (unsigned char)json[index];
    return length;
}

evtest_rc receipts_bench_answer_blob(const outcall_answered *answered, const char *json) {
    outcall_answered fixed = *answered;
    blob_number++;
    memset(blob_hash, 0xA5, sizeof blob_hash);
    blob_hash[0] = blob_number;
    blob_length = json_into(bench_blob_bytes, sizeof bench_blob_bytes, json);
    fixed.in_blob = 1;
    fixed.body_bytes = 0;
    memcpy(fixed.blob_hash, blob_hash, sizeof fixed.blob_hash);
    return step(ICASH_OUTCALL_ANSWERED, &fixed, sizeof fixed);
}

evtest_rc receipts_bench_answer_inline(const outcall_answered *answered, const char *json) {
    outcall_answered fixed = *answered;
    uint32_t length = json_into(bench_answer + sizeof fixed, OUTCALL_ANSWERED_TAIL_MAX, json);
    fixed.in_blob = 0;
    fixed.body_bytes = length;
    memcpy(bench_answer, &fixed, sizeof fixed);
    return step(ICASH_OUTCALL_ANSWERED, bench_answer, (uint32_t)sizeof fixed + length);
}

evtest_rc receipts_bench_tick(void) {
    clock_tick tick = {.missed = 0};
    return step(ICASH_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc receipts_bench_tick_at(uint32_t at_s) {
    clock_tick tick = {.at_s = at_s, .asked_s = at_s};
    return step(ICASH_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc receipts_bench_want(uint16_t operation, const icash_arg *arg) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = BENCH_CALL;
    want.service = BENCH_SERVICE;
    want.operation = operation;
    want.budget_ms = BENCH_BUDGET_MS;
    want.attempts_max = 1;
    memcpy(want.arg, arg, sizeof want.arg);
    return step(ICASH_OUTCALL_WANT, &want, sizeof want);
}

evtest_rc receipts_bench_refused(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refused;
    evtest_event event = event_of(EV_KIND_STEP_REFUSED, &refused, sizeof refused);
    evtest_rc delivered;
    memset(&refused, 0, sizeof refused);
    refused.origin_seq = origin_seq;
    refused.reason = EV_REFUSED_UNDECLARED_EMIT;
    refused.kind = OUTSIDE_FOREIGN_MONEY_SALES_PUT_RECEIPT;
    refused.origin_system = origin_system;
    delivered = evtest_kit_deliver(&kit, &event);
    if (delivered != EVTEST_OK) return delivered;
    bench_keep_outputs();
    return evtest_kit_fold_delivery(&kit, &event);
}

static bench_parsed parsed_of(uint32_t steps) {
    bench_parsed parsed;
    outcall_result result;
    memset(&parsed, 0, sizeof parsed);
    parsed.steps = steps;
    parsed.ended = receipts_bench_output(ICASH_OUTCALL_RESULT, &result, sizeof result);
    if (!parsed.ended) return parsed;
    parsed.commands = result.commands;
    parsed.retry_after_s = result.retry_after_s;
    parsed.http_status = result.http_status;
    parsed.outcome = result.outcome;
    parsed.exchanged = result.exchanged;
    memcpy(&parsed.done, result.done_arg, sizeof parsed.done);
    return parsed;
}

bench_parsed receipts_bench_walk(void) {
    uint32_t steps = 1;
    while (receipts_bench_find(ICASH_OUTCALL_RESULT, 0) == BENCH_NO_INDEX && steps <= BENCH_WALK_TICKS) {
        const icash_parse_receipts_receipts *receipts = bench_receipts();
        if (receipts == NULL || receipts->walk.open == 0 || receipts_bench_tick() != EVTEST_OK) break;
        steps++;
    }
    return parsed_of(steps);
}

bench_parsed receipts_bench_parse_body(uint16_t operation, const icash_arg *arg, uint16_t status, const char *json) {
    bench_parsed failed;
    uint64_t go_seq;
    outcall_answered answered;
    evtest_rc answer;
    memset(&failed, 0, sizeof failed);
    if (!receipts_bench_reset()) return failed;
    go_seq = receipts_bench_go(operation, arg);
    answered = receipts_bench_answered(go_seq);
    answered.status = status;
    if (go_seq == 0) return failed;
    if (operation != ICASH_OP_RECEIPT) answer = receipts_bench_answer_blob(&answered, json);
    else answer = receipts_bench_answer_inline(&answered, json);
    if (answer != EVTEST_OK) return failed;
    return receipts_bench_walk();
}

bench_parsed receipts_bench_parse(uint16_t operation, const icash_arg *arg, const char *json) {
    return receipts_bench_parse_body(operation, arg, 200, json);
}
