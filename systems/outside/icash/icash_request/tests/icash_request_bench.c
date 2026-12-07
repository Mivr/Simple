#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum {
    BENCH_AREA_BYTES = 1048576,
    BENCH_JOURNAL_BYTES = 4194304,
    BENCH_STEP_BYTES = 262144,
    BENCH_MICROS = 1000000,
    BENCH_MILLIS = 1000
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static icash_request_scratch bench_scratch;
static icash_request_state bench_state;
static outside_money_state bench_money_state;
static evtest_kit kit;
static int64_t bench_now_s = BENCH_NOW;
static uint64_t last_go_seq;
static uint64_t bench_starts;
static bool refusing;

static void refuser_on_record(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    (void)view;
    (void)head;
    (void)payload;
    if (refusing) (void)ev_reserve(out, ICASH_UNSURE, ICASH_UNSURE_BYTES);
}

static const ev_handler refuser_handlers[] = {
    {.kind = ICASH_OUTCALL_WANT, .least = sizeof(outcall_want), .entry = &outcall_want_entry,
     .handle = refuser_on_record},
    {.kind = ICASH_OUTCALL_REQUEST, .least = sizeof(outcall_request), .entry = &outcall_request_entry,
     .handle = refuser_on_record},
};

static const ev_module refuser_module = {.name = "icash.refuser", .handlers = refuser_handlers,
                                         .handler_count = sizeof refuser_handlers / sizeof refuser_handlers[0]};

static const ev_instance bench_instances[] = {
    {.module = &icash_request_module, .state = &bench_state, .state_bytes = sizeof bench_state},
    {.module = &refuser_module},
};

static const ev_instance bench_shared[] = {
    {.module = &outside_money_module, .state = &bench_money_state, .state_bytes = sizeof bench_money_state},
};

static const ev_subsystem bench_subsystem = {.name = "icash", .catalog = &icash_catalog, .instances = bench_instances,
                                             .instance_count = 2};

static const ev_kind_ref bench_inputs[] = {{ICASH_OUTCALL_GO, &outcall_go_entry}, {ICASH_OUTCALL_DONE, &outcall_done_entry}};

static bool open_kit(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "icash.request", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool icash_request_bench_open(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    kit.journal_used = 0;
    bench_now_s = BENCH_NOW;
    last_go_seq = 0;
    bench_starts = 0;
    refusing = false;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *icash_request_bench_kit(void) { return &kit; }

const icash_request_session *bench_session(void) { return evtest_state(&kit.bench, "icash.session", NULL); }

const outside_money_money *icash_request_bench_money(void) { return evtest_state(&kit.bench, "outside.money", NULL); }

bool icash_request_bench_preset(const icash_request_session *image) {
    return evtest_kit_preset(&kit, "icash.session", image, sizeof *image) == EVTEST_OK;
}

bool bench_session_open(void) {
    icash_request_session image;
    memset(&image, 0, sizeof image);
    image.session = ICASH_REQUEST_SESSION_OPEN;
    return icash_request_bench_preset(&image);
}

void icash_request_bench_at(int64_t utc_s) { bench_now_s = utc_s; }

void icash_request_bench_refusing(bool enabled) { refusing = enabled; }

evtest_rc icash_request_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_now_s * BENCH_MICROS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

icash_arg icash_request_bench_arg(void) {
    icash_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = BENCH_NOW;
    return arg;
}

outcall_go bench_go_of(uint16_t operation, const icash_arg *arg) {
    outcall_go outgoing;
    memset(&outgoing, 0, sizeof outgoing);
    outgoing.starts = 1;
    outgoing.start_by_us = bench_now_s * BENCH_MICROS + 5 * BENCH_MICROS;
    outgoing.deadline_us = outgoing.start_by_us + (int64_t)BENCH_BUDGET_MS * BENCH_MILLIS;
    outgoing.call = BENCH_CALL;
    outgoing.service = ICASH_REQUEST_SERVICE;
    outgoing.operation = operation;
    outgoing.budget_ms = BENCH_BUDGET_MS;
    outgoing.attempt = 1;
    if (arg != NULL) memcpy(outgoing.arg, arg, sizeof outgoing.arg);
    return outgoing;
}

evtest_rc icash_request_bench_step_go(const outcall_go *outgoing) {
    evtest_event event = {.kind = ICASH_OUTCALL_GO, .len = sizeof *outgoing, .payload = outgoing,
                          .time_us = bench_now_s * BENCH_MICROS, .stored = false};
    last_go_seq = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

evtest_rc icash_request_bench_go(uint16_t operation, const icash_arg *arg) {
    outcall_go outgoing = bench_go_of(operation, arg);
    return icash_request_bench_step_go(&outgoing);
}

uint64_t icash_request_bench_go_seq(void) { return last_go_seq; }

outcall_done bench_done_of(uint32_t call, uint16_t operation, uint8_t outcome, uint8_t answer) {
    outcall_done done;
    icash_done result;
    memset(&done, 0, sizeof done);
    memset(&result, 0, sizeof result);
    result.answer = answer;
    done.call = call;
    done.service = ICASH_REQUEST_SERVICE;
    done.operation = operation;
    done.outcome = outcome;
    done.attempts = 1;
    done.http_status = outcome == OUTCALL_OUTCOME_OK ? 200u : 0u;
    memcpy(done.done_arg, &result, sizeof done.done_arg);
    return done;
}

evtest_rc bench_step_done(const outcall_done *done) {
    evtest_event event = {.kind = ICASH_OUTCALL_DONE, .len = sizeof *done, .payload = done,
                          .time_us = bench_now_s * BENCH_MICROS, .stored = false};
    return evtest_kit_step(&kit, &event);
}

evtest_rc icash_request_bench_start(void) {
    bench_starts++;
    return evtest_kit_start(&kit, bench_starts, bench_now_s * BENCH_MICROS);
}

uint32_t icash_request_bench_outputs(void) { return evtest_output_count(&kit.bench); }

bool icash_request_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit.bench, index, head, payload);
}

bool bench_output_of(uint16_t kind, void *into, uint32_t length) {
    ev_head head;
    const unsigned char *payload = NULL;
    for (uint32_t index = 0; index < icash_request_bench_outputs(); index++) {
        if (!icash_request_bench_output(index, &head, &payload) || head.kind != kind) continue;
        if (head.len != length || payload == NULL) return false;
        memcpy(into, payload, length);
        return true;
    }
    return false;
}

bool icash_request_bench_result(outcall_result *result) {
    return icash_request_bench_outputs() >= 1 && bench_output_of(ICASH_OUTCALL_RESULT, result, sizeof *result) &&
           result->go_seq == last_go_seq;
}

bool icash_request_bench_refused(void) {
    outcall_result result;
    outcall_result want;
    if (icash_request_bench_outputs() != 1 || !icash_request_bench_result(&result)) return false;
    memset(&want, 0, sizeof want);
    want.go_seq = last_go_seq;
    want.outcome = OUTCALL_OUTCOME_REFUSED;
    return memcmp(&result, &want, sizeof want) == 0;
}
