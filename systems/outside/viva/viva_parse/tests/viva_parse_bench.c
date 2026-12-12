#include <stddef.h>
#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum {
    BENCH_AREA_BYTES = 131072,
    BENCH_JOURNAL_BYTES = 16777216,
    BENCH_STEP_BYTES = 131072,
    BENCH_ROOM_BYTES = OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX,
    BENCH_SECOND = 1000000,
    BENCH_BUDGET_MS = OUTCALL_BUDGET_MAX_MS,
    MODE_PLAIN = 1,
    MODE_QUEUED = 2
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_room[BENCH_ROOM_BYTES];
static viva_parse_scratch bench_scratch;
static viva_parse_state bench_state;
static viva_parse_state bench_initial;
static outcall_state bench_queue_state;
static evtest_kit kit;
static int opened_mode;
static bool refusing;
static bool blob_missing;
static const unsigned char *blob_bytes;
static uint32_t blob_length;
static uint32_t blob_reads;
static uint32_t blob_reads_step;
static uint32_t blob_reads_most;
static uint8_t blob_number;
static unsigned char blob_hash[OUTCALL_HASH_BYTES];
static uint64_t last_go_seq;
static int64_t bench_clock;

static void refuser_on_record(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, VIVA_UNSURE, VIVA_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = VIVA_PARSE_NEXT, .least = sizeof(viva_parse_next), .entry = &viva_parse_next_entry,
     .handle = refuser_on_record},
    {.kind = VIVA_OUTCALL_RESULT, .least = sizeof(outcall_result), .entry = &outcall_result_entry,
     .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "viva.refuser", .handlers = refuser_handlers,
                                         .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0]};

static const ev_instance plain_instances[] = {
    {.module = &viva_parse_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
    {.module = &refuser_module},
};

static const ev_instance queued_instances[] = {
    {.module = &viva_parse_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
    {.module = &refuser_module},
    {.module = &outcall_module, .state = &bench_queue_state, .state_bytes = sizeof bench_queue_state},
};

static const ev_subsystem plain_subsystem = {.name = "viva", .catalog = &viva_catalog, .instances = plain_instances,
                                             .instance_count = 2};

static const ev_subsystem queued_subsystem = {.name = "viva", .catalog = &viva_catalog, .instances = queued_instances,
                                              .instance_count = 3};

static const ev_kind_ref bench_inputs[] = {
    {.kind = VIVA_CLOCK_TICK, .entry = &clock_tick_entry},
    {.kind = VIVA_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
    {.kind = VIVA_OUTCALL_WANT, .entry = &outcall_want_entry},
};

static const unsigned char *bench_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    if (blob_missing || blob_bytes == NULL || memcmp(hash, blob_hash, sizeof blob_hash) != 0) return NULL;
    blob_reads++;
    blob_reads_step++;
    *bytes = blob_length;
    return blob_bytes;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need walk = viva_parse_need(&bench_state.walk, INT64_MIN);
    clockwake_need queue = outcall_need(&bench_queue_state.calls, time_known ? 0 : INT64_MIN);
    clockwake_need need = clockwake_least(walk, queue);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    (void)context;
    return judged;
}

static const evtest_need_config bench_need_config = {.need = bench_need, .wake_selector = "viva.walk",
                                                     .wake_offset = offsetof(viva_parse_walk, wake_s),
                                                     .tick_kind = VIVA_CLOCK_TICK, .wake_kind = VIVA_CLOCK_WAKE,
                                                     .posters = 2};

static bool open_kit(const ev_subsystem *subsystem) {
    evtest_config config = {.system_name = "outside", .subsystem = subsystem, .foreign = &outside_foreign,
                            .module = "viva.parse", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob,
                               .need = &bench_need_config};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void forget_all(void) {
    refusing = false;
    blob_missing = false;
    blob_bytes = NULL;
    blob_length = 0;
    blob_reads = 0;
    blob_reads_most = 0;
    last_go_seq = 0;
    bench_clock = (int64_t)BENCH_NOW * BENCH_SECOND;
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_forget();
}

static bool open_mode(int mode, const ev_subsystem *subsystem) {
    forget_all();
    if (opened_mode != mode || evtest_kit_spoiled(&kit)) opened_mode = open_kit(subsystem) ? mode : 0;
    if (opened_mode != mode) return false;
    kit.journal_used = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

bool viva_parse_bench_open(void) {
    return open_mode(MODE_PLAIN, &plain_subsystem);
}

bool bench_open_queued(void) {
    return open_mode(MODE_QUEUED, &queued_subsystem);
}

evtest_kit *viva_parse_bench_kit(void) {
    return &kit;
}

void viva_parse_bench_set_config(const viva_parse_config *config) {
    bench_initial.config = *config;
    (void)evtest_kit_refold(&kit);
}

void bench_start_config(viva_parse_config *config) {
    memset(config, 0, sizeof *config);
    config->start_day = BENCH_START_DAY;
    config->start_set = 1;
}

const viva_parse_walk *bench_walk(void) {
    return evtest_state(&kit.bench, "viva.walk", NULL);
}

viva_arg viva_parse_bench_arg(void) {
    viva_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = BENCH_NOW;
    return arg;
}

viva_arg bench_window_arg(void) {
    viva_arg arg = viva_parse_bench_arg();
    arg.from_utc = BENCH_WINTER_FROM;
    arg.to_utc = BENCH_WINTER_TO;
    return arg;
}

void viva_parse_bench_at(int64_t now_s) {
    bench_clock = now_s * BENCH_SECOND;
}

int64_t viva_parse_bench_now(void) {
    return bench_clock / BENCH_SECOND;
}

void viva_parse_bench_refusing(bool enabled) {
    refusing = enabled;
}

void bench_blob_missing(bool missing) {
    blob_missing = missing;
}

uint32_t bench_blob_reads(void) {
    return blob_reads;
}

uint32_t bench_blob_reads_most(void) {
    return blob_reads_most;
}

void bench_set_blob(const unsigned char *hash, core_str_t body) {
    memcpy(blob_hash, hash, sizeof blob_hash);
    blob_bytes = (const unsigned char *)body.ptr;
    blob_length = (uint32_t)body.len;
}

static evtest_rc step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = false};
    evtest_rc stepped;
    blob_reads_step = 0;
    stepped = evtest_kit_step(&kit, &event);
    if (blob_reads_step > blob_reads_most) blob_reads_most = blob_reads_step;
    bench_no_outputs();
    if (stepped == EVTEST_OK) bench_take_outputs();
    return stepped;
}

evtest_rc viva_parse_bench_fold(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc viva_parse_bench_deliver(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    bench_no_outputs();
    if (delivered != EVTEST_OK) return delivered;
    bench_take_outputs();
    return evtest_kit_fold_delivery(&kit, &event);
}

evtest_rc viva_parse_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 9, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .kind = OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN, .origin_system = origin_system};
    return viva_parse_bench_deliver(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal);
}

uint64_t bench_go(uint16_t operation, const viva_arg *arg) {
    outcall_go request;
    uint64_t seq = evtest_next_seq(&kit.bench);
    memset(&request, 0, sizeof request);
    request.starts = 1;
    request.start_by_us = bench_clock;
    request.deadline_us = bench_clock + (int64_t)BENCH_BUDGET_MS * 1000;
    request.call = BENCH_CALL;
    request.service = BENCH_SERVICE;
    request.operation = operation;
    request.budget_ms = BENCH_BUDGET_MS;
    request.attempt = 1;
    memcpy(request.arg, arg, sizeof request.arg);
    if (viva_parse_bench_fold(VIVA_OUTCALL_GO, &request, sizeof request, true) != EVTEST_OK) return 0;
    last_go_seq = seq;
    return seq;
}

uint64_t viva_parse_bench_last_go(void) {
    return last_go_seq;
}

outcall_answered bench_answered_of(uint16_t status) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = last_go_seq;
    answered.status = status;
    answered.outcome = VIVA_PARSE_DRIVER_ANSWERED;
    answered.exchanged = 1;
    return answered;
}

evtest_rc viva_parse_bench_answered(const outcall_answered *fixed, core_str_t body) {
    outcall_answered copy = *fixed;
    uint32_t tail = copy.in_blob != 0 ? 0 : (uint32_t)body.len;
    if (tail > sizeof bench_room - sizeof copy) return EVTEST_ARG;
    if (copy.in_blob == 0) copy.body_bytes = tail;
    if (copy.in_blob != 0) {
        blob_number++;
        memset(copy.blob_hash, 0x5A, sizeof copy.blob_hash);
        copy.blob_hash[0] = blob_number;
        memcpy(blob_hash, copy.blob_hash, sizeof blob_hash);
        blob_bytes = (const unsigned char *)body.ptr;
        blob_length = (uint32_t)body.len;
    }
    memcpy(bench_room, &copy, sizeof copy);
    if (tail > 0) memcpy(bench_room + sizeof copy, body.ptr, tail);
    return step(VIVA_OUTCALL_ANSWERED, bench_room, (uint32_t)sizeof copy + tail);
}

evtest_rc viva_parse_bench_answer(uint16_t status, core_str_t body) {
    outcall_answered fixed = bench_answered_of(status);
    return viva_parse_bench_answered(&fixed, body);
}

evtest_rc bench_answer_blob(uint16_t status, core_str_t body) {
    outcall_answered fixed = bench_answered_of(status);
    fixed.in_blob = 1;
    return viva_parse_bench_answered(&fixed, body);
}

evtest_rc viva_parse_bench_tick(void) {
    clock_tick tick;
    memset(&tick, 0, sizeof tick);
    bench_clock += BENCH_SECOND;
    return step(VIVA_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc viva_parse_bench_tick_at(uint32_t at_s) {
    clock_tick tick;
    memset(&tick, 0, sizeof tick);
    tick.at_s = at_s;
    tick.asked_s = 1;
    bench_clock += BENCH_SECOND;
    return step(VIVA_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc bench_want(uint16_t operation, const viva_arg *arg) {
    outcall_want want;
    memset(&want, 0, sizeof want);
    want.call = BENCH_CALL;
    want.service = BENCH_SERVICE;
    want.operation = operation;
    want.budget_ms = BENCH_BUDGET_MS;
    want.attempts_max = 1;
    memcpy(want.arg, arg, sizeof want.arg);
    return step(VIVA_OUTCALL_WANT, &want, sizeof want);
}
