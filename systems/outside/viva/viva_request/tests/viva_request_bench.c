#include <string.h>

#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

enum {
    BENCH_AREA_BYTES = 131072,
    BENCH_JOURNAL_BYTES = 1048576,
    BENCH_STEP_BYTES = 131072,
    BENCH_MICROS = 1000000,
    BENCH_MILLIS = 1000
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static viva_parse_scratch bench_scratch;
static viva_parse_state bench_state;
static viva_parse_state bench_initial;
static evtest_kit kit;
static int64_t bench_now_s = BENCH_WINTER_NOW;
static uint64_t last_go_seq;

static const ev_instance bench_instances[] = {
    {.module = &viva_parse_module, .state = &bench_state, .initial = &bench_initial, .state_bytes = sizeof bench_state},
    {.module = &viva_request_module},
};

static const ev_subsystem bench_subsystem = {.name = "viva", .catalog = &viva_catalog, .instances = bench_instances,
                                             .instance_count = sizeof bench_instances / sizeof bench_instances[0]};

static const ev_kind_ref bench_inputs[] = {
    {.kind = VIVA_OUTCALL_GO, .entry = &outcall_go_entry},
    {.kind = VIVA_CLOCK_TICK, .entry = &clock_tick_entry},
    {.kind = VIVA_OUTCALL_ANSWERED, .entry = &outcall_answered_entry},
};

static bool open_kit(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .module = "viva.request", .area = bench_area, .area_bytes = sizeof bench_area,
                            .scratch = &bench_scratch, .scratch_bytes = sizeof bench_scratch,
                            .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

static void default_config(void) {
    memset(&bench_initial, 0, sizeof bench_initial);
    bench_initial.config.start_day = BENCH_OCTOBER_FIRST;
    bench_initial.config.start_set = 0;
}

bool viva_request_bench_open(void) {
    static bool opened;
    default_config();
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    kit.journal_used = 0;
    bench_now_s = BENCH_WINTER_NOW;
    last_go_seq = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *viva_request_bench_kit(void) { return &kit; }

const viva_parse_config *viva_request_bench_config(void) { return evtest_state(&kit.bench, "viva.config", NULL); }

void bench_set_config(const viva_parse_config *config) {
    bench_initial.config = *config;
    (void)evtest_kit_refold(&kit);
}

void bench_no_start(void) {
    viva_parse_config config;
    memset(&config, 0, sizeof config);
    bench_set_config(&config);
}

void viva_request_bench_at(int64_t utc_s) { bench_now_s = utc_s; }

viva_arg viva_request_bench_arg(int64_t now_utc) {
    viva_arg arg;
    memset(&arg, 0, sizeof arg);
    arg.now_utc = now_utc;
    return arg;
}

viva_arg bench_window(int64_t now_utc, int64_t from_utc, int64_t to_utc) {
    viva_arg arg = viva_request_bench_arg(now_utc);
    arg.from_utc = from_utc;
    arg.to_utc = to_utc;
    return arg;
}

evtest_rc viva_request_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_now_s * BENCH_MICROS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

outcall_go viva_request_bench_go_of(uint16_t operation, const viva_arg *arg) {
    outcall_go outgoing;
    memset(&outgoing, 0, sizeof outgoing);
    outgoing.starts = 1;
    outgoing.start_by_us = bench_now_s * BENCH_MICROS + 5 * BENCH_MICROS;
    outgoing.deadline_us = outgoing.start_by_us + (int64_t)BENCH_BUDGET_MS * BENCH_MILLIS;
    outgoing.call = BENCH_CALL;
    outgoing.service = VIVA_REQUEST_SERVICE;
    outgoing.operation = operation;
    outgoing.budget_ms = BENCH_BUDGET_MS;
    outgoing.attempt = 1;
    if (arg != NULL) memcpy(outgoing.arg, arg, sizeof outgoing.arg);
    return outgoing;
}

evtest_rc bench_step_go(const outcall_go *outgoing) {
    evtest_event event = {.kind = VIVA_OUTCALL_GO, .len = sizeof *outgoing, .payload = outgoing,
                          .time_us = bench_now_s * BENCH_MICROS, .stored = false};
    last_go_seq = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

evtest_rc viva_request_bench_go(uint16_t operation, const viva_arg *arg) {
    outcall_go outgoing = viva_request_bench_go_of(operation, arg);
    return bench_step_go(&outgoing);
}

uint64_t bench_go_seq(void) { return last_go_seq; }

uint32_t viva_request_bench_outputs(void) { return evtest_output_count(&kit.bench); }

bool viva_request_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit.bench, index, head, payload);
}

bool viva_request_bench_refused(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    outcall_result want;
    if (viva_request_bench_outputs() != 1 || !viva_request_bench_output(0, &head, &payload) || head.kind != VIVA_OUTCALL_RESULT) return false;
    if (head.len != sizeof result) return false;
    memcpy(&result, payload, sizeof result);
    memset(&want, 0, sizeof want);
    want.go_seq = last_go_seq;
    want.outcome = OUTCALL_OUTCOME_REFUSED;
    return memcmp(&result, &want, sizeof want) == 0;
}

bool bench_sent_of(bench_sent *sent) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(sent, 0, sizeof *sent);
    if (viva_request_bench_outputs() != 1 || !viva_request_bench_output(0, &head, &payload) || head.kind != VIVA_OUTCALL_REQUEST) return false;
    if (head.len < sizeof sent->fixed) return false;
    memcpy(&sent->fixed, payload, sizeof sent->fixed);
    if (sent->fixed.go_seq != last_go_seq) return false;
    if (!bench_parts_of(payload + sizeof sent->fixed, head.len - (uint32_t)sizeof sent->fixed, &sent->fixed,
                        &sent->parts)) {
        return false;
    }
    return bench_fill_sent(sent);
}

bool viva_request_bench_built(uint16_t operation, const viva_arg *arg, bench_sent *sent) {
    return viva_request_bench_go(operation, arg) == EVTEST_OK && bench_sent_of(sent);
}

bool viva_request_bench_built_as(uint16_t operation, const viva_arg *arg, const bench_expected *expected) {
    static bench_sent sent;
    return viva_request_bench_built(operation, arg, &sent) && bench_sent_is(&sent, expected);
}

bool bench_refused_go(uint16_t operation, const viva_arg *arg) {
    return viva_request_bench_go(operation, arg) == EVTEST_OK && viva_request_bench_refused();
}
