#include <string.h>

#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum {
    BENCH_AREA_BYTES = 1048576,
    BENCH_JOURNAL_BYTES = 4194304,
    BENCH_STEP_BYTES = 262144,
    BENCH_MICROS = 1000000,
    BENCH_MILLIS = 1000
};

static _Alignas(8) unsigned char bench_area[BENCH_AREA_BYTES];
static _Alignas(8) unsigned char bench_journal[BENCH_JOURNAL_BYTES];
static d1_request_scratch bench_scratch;
static outside_venue_state bench_venue_state;
static evtest_kit kit;
static int64_t bench_now_s = BENCH_AT_UTC;
static uint64_t last_go_seq;

static const ev_instance bench_instances[] = {{.module = &d1_request_module}};

static const ev_instance bench_shared[] = {
    {.module = &outside_venue_module, .state = &bench_venue_state, .state_bytes = sizeof bench_venue_state},
};

static const ev_subsystem bench_subsystem = {.name = "d1", .catalog = &d1_catalog, .instances = bench_instances,
                                             .instance_count = 1};

static const ev_kind_ref bench_inputs[] = {{D1_OUTCALL_GO, &outcall_go_entry}};

static bool open_kit(void) {
    evtest_config config = {.system_name = "outside", .subsystem = &bench_subsystem, .foreign = &outside_foreign,
                            .shared = bench_shared, .shared_count = 1, .module = "d1.request", .area = bench_area,
                            .area_bytes = sizeof bench_area, .scratch = &bench_scratch,
                            .scratch_bytes = sizeof bench_scratch, .system_number = BENCH_SYSTEM};
    evtest_kit_config extra = {.journal = bench_journal, .journal_bytes = sizeof bench_journal,
                               .step_bytes = BENCH_STEP_BYTES, .inputs = bench_inputs,
                               .input_count = sizeof bench_inputs / sizeof bench_inputs[0]};
    return evtest_kit_open(&kit, &config, &extra, NULL) == EVTEST_OK;
}

bool d1_request_bench_open(void) {
    static bool opened;
    if (!opened || evtest_kit_spoiled(&kit)) opened = open_kit();
    if (!opened) return false;
    kit.journal_used = 0;
    bench_now_s = BENCH_AT_UTC;
    last_go_seq = 0;
    return evtest_kit_refold(&kit) == EVTEST_OK;
}

evtest_kit *d1_request_bench_kit(void) { return &kit; }

const outside_venue_venue *d1_request_bench_venue(void) { return evtest_state(&kit.bench, "outside.venue", NULL); }

void d1_request_bench_at(int64_t utc_s) { bench_now_s = utc_s; }

evtest_rc d1_request_bench_fold(uint16_t kind, const void *payload, uint32_t length) {
    evtest_event event = {.kind = kind, .len = length, .payload = payload, .time_us = bench_now_s * BENCH_MICROS,
                          .stored = true};
    return evtest_kit_fold(&kit, &event);
}

outcall_go d1_request_bench_go_of(uint16_t operation, const void *arg) {
    outcall_go outgoing;
    memset(&outgoing, 0, sizeof outgoing);
    outgoing.starts = 1;
    outgoing.start_by_us = bench_now_s * BENCH_MICROS + 5 * BENCH_MICROS;
    outgoing.deadline_us = outgoing.start_by_us + (int64_t)BENCH_BUDGET_MS * BENCH_MILLIS;
    outgoing.call = BENCH_CALL;
    outgoing.service = D1_REQUEST_SERVICE;
    outgoing.operation = operation;
    outgoing.budget_ms = BENCH_BUDGET_MS;
    outgoing.attempt = 1;
    if (arg != NULL) memcpy(outgoing.arg, arg, sizeof outgoing.arg);
    return outgoing;
}

evtest_rc d1_request_bench_step_go(const outcall_go *outgoing) {
    evtest_event event = {.kind = D1_OUTCALL_GO, .len = sizeof *outgoing, .payload = outgoing,
                          .time_us = bench_now_s * BENCH_MICROS, .stored = false};
    last_go_seq = evtest_next_seq(&kit.bench);
    return evtest_kit_step(&kit, &event);
}

evtest_rc d1_request_bench_go(uint16_t operation, const void *arg) {
    outcall_go outgoing = d1_request_bench_go_of(operation, arg);
    return d1_request_bench_step_go(&outgoing);
}

uint64_t d1_request_bench_go_seq(void) { return last_go_seq; }

uint32_t d1_request_bench_outputs(void) { return evtest_output_count(&kit.bench); }

bool d1_request_bench_output(uint32_t index, ev_head *head, const unsigned char **payload) {
    return evtest_output(&kit.bench, index, head, payload);
}

bool d1_request_bench_refused(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    outcall_result result;
    outcall_result want;
    if (d1_request_bench_outputs() != 1 || !d1_request_bench_output(0, &head, &payload) || head.kind != D1_OUTCALL_RESULT) return false;
    if (head.len != sizeof result) return false;
    memcpy(&result, payload, sizeof result);
    memset(&want, 0, sizeof want);
    want.go_seq = last_go_seq;
    want.outcome = OUTCALL_OUTCOME_REFUSED;
    return memcmp(&result, &want, sizeof want) == 0;
}

bool d1_request_bench_fill_sent(bench_sent *sent) {
    const bench_secrets *secrets = bench_default_secrets();
    if (d1_request_bench_fill(sent->parts.path, CRED_PATH_MAX, secrets, &sent->path) != CRED_OK) return false;
    if (d1_request_bench_fill(sent->parts.auth, CRED_AUTHORIZATION_MAX, secrets, &sent->auth) != CRED_OK) return false;
    return d1_request_bench_fill(sent->parts.body, CRED_BODY_MAX, secrets, &sent->body) == CRED_OK;
}

bool d1_request_bench_sent_of(bench_sent *sent) {
    ev_head head;
    const unsigned char *payload = NULL;
    memset(sent, 0, sizeof *sent);
    if (d1_request_bench_outputs() != 1 || !d1_request_bench_output(0, &head, &payload) || head.kind != D1_OUTCALL_REQUEST) return false;
    if (head.len < sizeof sent->fixed) return false;
    memcpy(&sent->fixed, payload, sizeof sent->fixed);
    if (sent->fixed.go_seq != last_go_seq) return false;
    if (!d1_request_bench_parts_of(payload + sizeof sent->fixed, head.len - (uint32_t)sizeof sent->fixed, &sent->fixed,
                        &sent->parts)) {
        return false;
    }
    return d1_request_bench_fill_sent(sent);
}

bool d1_request_bench_built(uint16_t operation, const void *arg, bench_sent *sent) {
    return d1_request_bench_go(operation, arg) == EVTEST_OK && d1_request_bench_sent_of(sent);
}

const char *bench_body_of(const char *sql, const char *params) {
    static char room[BENCH_BODY_ROOM];
    core_buf_t body;
    (void)core_buf_init(&body, room, sizeof room - 1);
    core_buf_put_str(&body, core_str_from_cstr("{\"sql\":\""));
    core_buf_put_str(&body, core_str_from_cstr(sql));
    core_buf_put_str(&body, core_str_from_cstr("\",\"params\":["));
    core_buf_put_str(&body, core_str_from_cstr(params));
    core_buf_put_str(&body, core_str_from_cstr("]}"));
    room[core_buf_len(&body)] = '\0';
    return room;
}

bool bench_body_is(const bench_sent *sent, const char *sql, const char *params) {
    const char *want = bench_body_of(sql, params);
    return sent->body.len == strlen(want) && memcmp(sent->body.ptr, want, sent->body.len) == 0;
}
