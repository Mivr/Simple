#include <stddef.h>
#include <string.h>

#include "systems/outside/d1/d1_parse/tests/d1_parse_bench.h"

enum {
    BENCH_AREA_BYTES = 4194304,
    BENCH_JOURNAL_BYTES = 16777216,
    BENCH_STEP_BYTES = 1048576,
    BENCH_LOG_BYTES = 8388608,
    BENCH_RECORD_BYTES = 70000,
    BENCH_SECOND = 1000000,
    BENCH_BUDGET_MS = 10000
};

typedef struct taken {
    uint16_t kind;
    uint32_t length;
    uint32_t offset;
    uint64_t seq;
} taken;

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static _Alignas(8) unsigned char bench_log[BENCH_LOG_BYTES];
static _Alignas(8) unsigned char bench_record_room[BENCH_RECORD_BYTES];
static d1_parse_scratch bench_scratch;
static d1_parse_state bench_state;
static d1_parse_state bench_initial;
static evtest_kit kit;
static taken taken_list[BENCH_TAKEN_MAX];
static uint32_t taken_count;
static uint32_t log_used;
static uint32_t last_outputs;
static uint64_t last_go_seq;
static int64_t bench_clock;
static const unsigned char *blob_bytes;
static uint32_t blob_length;
static unsigned char blob_hash[OUTCALL_HASH_BYTES];

static const ev_instance bench_instances[] = {
    {.module = &d1_parse_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
};

static const ev_subsystem bench_subsystem = {.name = "d1", .catalog = &d1_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {
    {.kind = D1_CLOCK_TICK, .entry = &clock_tick_entry},
    {.kind = D1_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static const unsigned char *bench_blob(void *context, const unsigned char *hash, uint32_t *bytes) {
    (void)context;
    *bytes = 0;
    if (blob_bytes == NULL || memcmp(hash, blob_hash, sizeof blob_hash) != 0) return NULL;
    *bytes = blob_length;
    return blob_bytes;
}

static evtest_need bench_need(const evtest *bench, void *context, bool time_known) {
    clockwake_need need = d1_parse_need(&bench_state.walk, INT64_MIN);
    evtest_need judged = {.seconds = need.seconds, .data_time = need.data_time};
    (void)bench;
    (void)context;
    (void)time_known;
    return judged;
}

static const evtest_need_config bench_need_config = {.need = bench_need, .wake_selector = "d1.walk",
                                                     .wake_offset = offsetof(d1_parse_walk, wake_s),
                                                     .tick_kind = D1_CLOCK_TICK, .wake_kind = D1_CLOCK_WAKE};

static bool open_kit(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .module = "d1.parse", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0], .blobs = bench_blob,
                               .need = &bench_need_config};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void brand_at(d1_parse_brand *brand, const char *outside, const char *name, const char *url) {
    memset(brand, 0, sizeof *brand);
    fx_id(outside, brand->outside);
    brand->name_bytes = (uint8_t)strlen(name);
    brand->url_bytes = (uint8_t)strlen(url);
    memcpy(brand->name, name, brand->name_bytes);
    memcpy(brand->url, url, brand->url_bytes);
}

void bench_default_brands(d1_parse_brands *brands) {
    memset(brands, 0, sizeof *brands);
    brand_at(&brands->brand[0], fx_brand_one, "Lantern Hall", "https://lantern.example/nights");
    brand_at(&brands->brand[1], fx_brand_two, "Кафе Пример", "https://cafe.example/program");
    brands->brand[0].brand = 1;
    brands->brand[1].brand = 2;
    brands->count = 2;
}

void bench_set_brands(const d1_parse_brands *brands) {
    bench_initial.brands = *brands;
    (void)evtest_kit_refold(&kit);
}

bool d1_parse_bench_open(void) {
    static bool opened;
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_default_brands(&bench_initial.brands);
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    kit.journal_used = 0;
    d1_parse_bench_forget();
    last_go_seq = 0;
    blob_bytes = NULL;
    blob_length = 0;
    bench_clock = (int64_t)1830000000 * BENCH_SECOND;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *d1_parse_bench_kit(void) { return &kit; }

const d1_parse_walk *d1_parse_bench_walk(void) { return evtest_state(&kit.bench, "d1.walk", NULL); }

void d1_parse_bench_forget(void) {
    taken_count = 0;
    log_used = 0;
    last_outputs = 0;
}

static void take(const ev_head *head, const unsigned char *payload) {
    if (taken_count >= BENCH_TAKEN_MAX || head->len > BENCH_LOG_BYTES - log_used) return;
    taken_list[taken_count] = (taken){.kind = head->kind, .length = head->len, .offset = log_used, .seq = head->seq};
    memcpy(bench_log + log_used, payload, head->len);
    log_used += (head->len + 7u) & ~7u;
    taken_count++;
}

static void take_outputs(void) {
    last_outputs = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < last_outputs; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&kit.bench, index, &head, &payload)) take(&head, payload);
    }
}

static evtest_rc step(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = false};
    evtest_rc stepped = evtest_kit_step(&kit, &event);
    last_outputs = 0;
    if (stepped == EVTEST_OK) take_outputs();
    return stepped;
}

evtest_rc d1_parse_bench_fold(uint16_t kind, const void *payload, uint32_t length, bool stored) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = stored};
    return evtest_kit_fold(&kit, &event);
}

evtest_rc d1_parse_bench_deliver(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_clock, .stored = true};
    evtest_rc delivered = evtest_kit_deliver(&kit, &event);
    last_outputs = 0;
    if (delivered != EVTEST_OK) return delivered;
    take_outputs();
    return evtest_kit_fold_delivery(&kit, &event);
}

evtest_rc d1_parse_bench_refusal(uint64_t origin_seq, uint16_t origin_system) {
    ev_step_refused refusal = {.at_seq = 9, .origin_seq = origin_seq, .reason = EV_REFUSED_UNDECLARED_EMIT,
                               .module = 0, .kind = OUTSIDE_FOREIGN_CALENDAR_PUT_EVENT, .emit_kind = 0,
                               .origin_system = origin_system};
    return d1_parse_bench_deliver(EV_KIND_STEP_REFUSED, &refusal, sizeof refusal);
}

uint64_t d1_parse_bench_go(uint16_t operation, const void *arg) {
    outcall_go request;
    uint64_t seq = evtest_next_seq(&kit.bench);
    memset(&request, 0, sizeof request);
    request.start_by_us = bench_clock;
    request.deadline_us = bench_clock + (int64_t)BENCH_BUDGET_MS * 1000;
    request.call = BENCH_CALL;
    request.service = BENCH_SERVICE;
    request.operation = operation;
    request.budget_ms = BENCH_BUDGET_MS;
    request.attempt = 1;
    memcpy(request.arg, arg, sizeof request.arg);
    if (d1_parse_bench_fold(D1_OUTCALL_GO, &request, sizeof request, true) != EVTEST_OK) return 0;
    last_go_seq = seq;
    return seq;
}

uint64_t bench_last_go(void) { return last_go_seq; }

outcall_answered d1_parse_bench_answered_of(uint16_t status) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = last_go_seq;
    answered.status = status;
    answered.outcome = D1_PARSE_DRIVER_ANSWERED;
    answered.exchanged = 1;
    return answered;
}

evtest_rc d1_parse_bench_answered(const outcall_answered *fixed, core_str_t body) {
    outcall_answered copy = *fixed;
    uint32_t tail = copy.in_blob != 0 ? 0 : (uint32_t)body.len;
    if (tail > sizeof bench_record_room - sizeof copy) return EVTEST_ARG;
    if (copy.in_blob == 0) copy.body_bytes = tail;
    memcpy(bench_record_room, &copy, sizeof copy);
    if (tail > 0) memcpy(bench_record_room + sizeof copy, body.ptr, tail);
    return step(D1_OUTCALL_ANSWERED, bench_record_room, (uint32_t)sizeof copy + tail);
}

evtest_rc d1_parse_bench_answer(uint16_t status, core_str_t body) {
    outcall_answered fixed = d1_parse_bench_answered_of(status);
    return d1_parse_bench_answered(&fixed, body);
}

evtest_rc d1_parse_bench_answer_blob(uint16_t status, core_str_t body) {
    outcall_answered fixed = d1_parse_bench_answered_of(status);
    fixed.in_blob = 1;
    memset(fixed.blob_hash, 0x5A, sizeof fixed.blob_hash);
    fixed.blob_hash[0] = (unsigned char)(last_go_seq & 0xFF);
    memcpy(blob_hash, fixed.blob_hash, sizeof blob_hash);
    blob_bytes = (const unsigned char *)body.ptr;
    blob_length = (uint32_t)body.len;
    return d1_parse_bench_answered(&fixed, body);
}

evtest_rc d1_parse_bench_tick(void) {
    clock_tick tick;
    memset(&tick, 0, sizeof tick);
    bench_clock += BENCH_SECOND;
    return step(D1_CLOCK_TICK, &tick, sizeof tick);
}

evtest_rc d1_parse_bench_tick_at(uint32_t at_s) {
    clock_tick tick;
    memset(&tick, 0, sizeof tick);
    tick.at_s = at_s;
    tick.asked_s = 1;
    bench_clock += BENCH_SECOND;
    return step(D1_CLOCK_TICK, &tick, sizeof tick);
}

uint32_t bench_ticks_until_result(uint32_t most) {
    for (uint32_t ticks = 1; ticks <= most; ticks++) {
        if (d1_parse_bench_tick() != EVTEST_OK) return 0;
        if (bench_result(NULL)) return ticks;
    }
    return 0;
}

uint32_t bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < taken_count; index++) found += taken_list[index].kind == kind ? 1u : 0u;
    return found;
}

uint32_t bench_total(void) { return taken_count; }

uint32_t d1_parse_bench_step_outputs(void) { return last_outputs; }

const unsigned char *d1_parse_bench_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < taken_count; index++) {
        if (taken_list[index].kind != kind || seen++ != nth) continue;
        if (length != NULL) *length = taken_list[index].length;
        if (seq != NULL) *seq = taken_list[index].seq;
        return bench_log + taken_list[index].offset;
    }
    return NULL;
}

bool bench_result(outcall_result *result) {
    uint32_t count = bench_count(D1_OUTCALL_RESULT);
    const unsigned char *record = count == 0 ? NULL : d1_parse_bench_record(D1_OUTCALL_RESULT, count - 1, NULL, NULL);
    if (record == NULL) return false;
    if (result != NULL) memcpy(result, record, sizeof *result);
    return true;
}

uint8_t d1_parse_bench_call(uint16_t operation, const void *arg, uint16_t status, core_str_t body) {
    outcall_result result;
    d1_parse_bench_forget();
    if (d1_parse_bench_go(operation, arg) == 0) return UINT8_MAX;
    if (body.len <= OUTCALL_ANSWERED_TAIL_MAX && d1_parse_bench_answer(status, body) != EVTEST_OK) return UINT8_MAX;
    if (body.len > OUTCALL_ANSWERED_TAIL_MAX && d1_parse_bench_answer_blob(status, body) != EVTEST_OK) return UINT8_MAX;
    return bench_result(&result) ? result.outcome : UINT8_MAX - 1;
}

uint8_t bench_call_done(uint16_t operation, const void *arg, core_str_t body, void *done) {
    outcall_result result;
    uint8_t outcome = d1_parse_bench_call(operation, arg, BENCH_HTTP_OK, body);
    if (!bench_result(&result)) return outcome;
    memcpy(done, result.done_arg, sizeof result.done_arg);
    return outcome;
}

uint8_t bench_walk_call(uint16_t operation, const void *arg, core_str_t body, void *done) {
    outcall_result result;
    d1_parse_bench_forget();
    if (d1_parse_bench_go(operation, arg) == 0 || d1_parse_bench_answer_blob(BENCH_HTTP_OK, body) != EVTEST_OK) return UINT8_MAX;
    if (!bench_result(NULL) && bench_ticks_until_result(D1_PARSE_SLICES_MAX + 2) == 0) return UINT8_MAX - 1;
    if (!bench_result(&result)) return UINT8_MAX - 1;
    if (done != NULL) memcpy(done, result.done_arg, sizeof result.done_arg);
    return result.outcome;
}

bool d1_parse_bench_is(uint32_t index, const bench_expect *expected) {
    const taken *item = index < taken_count ? &taken_list[index] : NULL;
    const unsigned char *bytes;
    if (item == NULL || item->kind != expected->kind || item->length != expected->fixed_bytes + expected->tail.len) {
        return false;
    }
    bytes = bench_log + item->offset;
    if (memcmp(bytes, expected->fixed, expected->fixed_bytes) != 0) return false;
    return expected->tail.len == 0 || memcmp(bytes + expected->fixed_bytes, expected->tail.ptr, expected->tail.len) == 0;
}
