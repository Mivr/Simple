#include <stdlib.h>
#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_direct.h"
#include "systems/outside/icash/icash_request/tests/icash_request_fuzz_input.h"
#include "systems/outside/icash/icash_request/tests/icash_request_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { RECORDS_MASK = 15, RECORDS_MAX = 12, FACTS_MASK = 7, SCENARIO_MARK = 8, KIT_MARK = 0xF0, LOGIN_BUDGET = 10000 };

static const direct_setup full = {.scratch_bytes = sizeof(icash_request_scratch), .reads = 2};
static fuzz_record facts[FACTS_MASK + 1 + FUZZ_SCENARIO_RECORDS];
static fuzz_record records[RECORDS_MASK + 1];
static model_request expected;
static bench_sent sent;
static model_session model;

static void require(bool holds) {
    if (!holds) abort();
}

static void model_seed(const icash_request_session *raw) {
    icash_request_model_open(&model);
    model.nonce = raw->last_nonce;
    model.login_call = raw->login_call;
    model.asked_utc = raw->asked_utc;
    model.open = raw->session == 1;
    model.waiting = raw->login_open != 0;
    model.failed = raw->failed != 0;
    model.failure_outcome = raw->failure_outcome;
    model.failure_status = raw->failure_status;
    memcpy(model.failure_done, raw->failure_done, sizeof model.failure_done);
}

static bool result_is(const outcall_result *result, uint8_t outcome, uint16_t status, const uint8_t *done) {
    if (result->go_seq != DIRECT_GO_SEQ || result->outcome != outcome || result->http_status != status) return false;
    if (result->exchanged != 0 || result->retry_after_s != 0 || result->commands != 0) return false;
    return memcmp(result->done_arg, done, sizeof result->done_arg) == 0;
}

static void check_report_at(uint32_t place) {
    outcall_result result;
    uint8_t outcome = model.failure_outcome;
    if (outcome == 0 || outcome > OUTCALL_OUTCOME_MAX) outcome = OUTCALL_OUTCOME_BAD_ANSWER;
    require(direct_outputs() == place + 1u && direct_output_at(place).kind == ICASH_OUTCALL_RESULT);
    memcpy(&result, direct_output_at(place).payload, sizeof result);
    require(result_is(&result, outcome, model.failure_status <= 599 ? model.failure_status : 0, model.failure_done));
}

static void check_want(const outcall_go *outgoing) {
    outcall_want want;
    icash_arg arg;
    icash_arg sent_arg;
    memcpy(&arg, outgoing->arg, sizeof arg);
    require(direct_outputs() == 2 && direct_output_at(0).kind == ICASH_OUTCALL_WANT);
    memcpy(&want, direct_output_at(0).payload, sizeof want);
    memcpy(&sent_arg, want.arg, sizeof sent_arg);
    require(want.call == (model.login_call == UINT32_MAX ? 1u : model.login_call + 1u) && want.service == 1);
    require(want.operation == 0 && want.budget_ms == LOGIN_BUDGET && want.attempts_max == 1);
    require(sent_arg.now_utc == arg.now_utc && sent_arg.from_utc == 0 && sent_arg.item_id == 0);
}

static void check_ask(const outcall_go *outgoing) {
    uint8_t lost[MODEL_DONE_BYTES] = {0};
    outcall_result result;
    lost[32] = ICASH_ANSWER_SESSION_LOST;
    lost[33] = ICASH_DONE_LOGIN_ASKED;
    check_want(outgoing);
    memcpy(&result, direct_output_at(1).payload, sizeof result);
    require(result_is(&result, OUTCALL_OUTCOME_REFUSED, 0, lost));
}

static void check_retry(const outcall_go *outgoing) {
    check_want(outgoing);
    check_report_at(1);
}

static bool same(core_str_t text, const char *want, size_t len) { return text.len == len && memcmp(text.ptr, want, len) == 0; }

static void check_send(const outcall_go *outgoing) {
    char path[64] = "/clientapi/v1/";
    uint32_t budget = outgoing->budget_ms > OUTCALL_BUDGET_MAX_MS ? (uint32_t)OUTCALL_BUDGET_MAX_MS : outgoing->budget_ms;
    if (!icash_request_model_build(&model, icash_request_direct_money(), outgoing, &expected)) {
        require(icash_request_direct_refused());
        return;
    }
    require(icash_request_direct_sent(&sent));
    strcat(path, expected.method_name);
    require(same(sent.path, path, strlen(path)) && same(sent.body, expected.body, expected.len));
    require(sent.fixed.to_blob == (expected.blob ? 1u : 0u) && (sent.fixed.capture_bytes > 0) == expected.capture);
    require(sent.fixed.budget_ms == budget && sent.fixed.starts == outgoing->starts && sent.fixed.auth_bytes == 0);
    require(same(sent.parts.host, "v5.icash.bg", 11) && same(sent.parts.method, "POST", 4));
}

static void check_go(const outcall_go *outgoing) {
    model_kind kind = model_kind_of(&model, outgoing);
    if (kind == MODEL_REFUSE) require(icash_request_direct_refused());
    if (kind == MODEL_REPORT) check_report_at(0);
    if (kind == MODEL_RETRY) check_retry(outgoing);
    if (kind == MODEL_ASK) check_ask(outgoing);
    if (kind == MODEL_SEND) check_send(outgoing);
}

static void run_direct(fuzz_input *input, size_t fact_count, size_t record_count) {
    outcall_go outgoing;
    icash_request_direct_open();
    for (size_t index = 0; index < fact_count; index++) direct_fold_money(facts[index].kind, facts[index].payload, facts[index].length);
    fuzz_raw_session(input, direct_session());
    model_seed(direct_session());
    for (size_t index = 0; index < record_count; index++) {
        direct_fold_session(records[index].kind, records[index].payload, records[index].length);
        icash_request_model_fold(&model, records[index].kind, records[index].payload);
        require(icash_request_model_same(&model, direct_session()));
    }
    outgoing = icash_request_fuzz_go(input, false);
    require(icash_request_direct_go(&outgoing, &full));
    check_go(&outgoing);
    direct_fold_session(ICASH_OUTCALL_GO, &outgoing, sizeof outgoing);
    icash_request_model_fold(&model, ICASH_OUTCALL_GO, &outgoing);
    require(icash_request_model_same(&model, direct_session()));
}

static void fold_outputs(void) {
    ev_head head;
    const unsigned char *payload;
    for (uint32_t index = 0; index < icash_request_bench_outputs(); index++) {
        require(icash_request_bench_output(index, &head, &payload));
        icash_request_model_fold(&model, head.kind, payload);
    }
}

static bool report_looks_refused(void) {
    static const uint8_t zero[MODEL_DONE_BYTES];
    bool silent = model.failure_status == 0 || model.failure_status > OUTCALL_STATUS_MAX;
    return model.failure_outcome == OUTCALL_OUTCOME_REFUSED && silent && memcmp(model.failure_done, zero, sizeof zero) == 0;
}

static void run_kit(fuzz_input *input, size_t fact_count, size_t record_count) {
    icash_request_session raw;
    outcall_go outgoing;
    model_kind kind;
    bool refusal;
    require(icash_request_bench_open());
    for (size_t index = 0; index < fact_count; index++) (void)icash_request_bench_fold(facts[index].kind, facts[index].payload, facts[index].length);
    fuzz_raw_session(input, &raw);
    require(icash_request_bench_preset(&raw));
    model_seed(&raw);
    for (size_t index = 0; index < record_count; index++) {
        if (records[index].kind == EV_KIND_STARTED) continue;
        require(icash_request_bench_fold(records[index].kind, records[index].payload, records[index].length) == EVTEST_OK);
        icash_request_model_fold(&model, records[index].kind, records[index].payload);
    }
    require(icash_request_model_same(&model, bench_session()));
    outgoing = icash_request_fuzz_go(input, true);
    kind = model_kind_of(&model, &outgoing);
    refusal = kind == MODEL_REFUSE || (kind == MODEL_SEND && !icash_request_model_build(&model, icash_request_bench_money(), &outgoing, &expected));
    refusal = refusal || (kind == MODEL_REPORT && report_looks_refused());
    require(icash_request_bench_step_go(&outgoing) == EVTEST_OK && refusal == icash_request_bench_refused());
    icash_request_model_fold(&model, ICASH_OUTCALL_GO, &outgoing);
    fold_outputs();
    require(icash_request_model_same(&model, bench_session()));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {.data = data, .size = size, .place = 0};
    uint8_t head = icash_request_fuzz_byte(&input);
    uint8_t shape = icash_request_fuzz_byte(&input);
    size_t fact_count = (shape & SCENARIO_MARK) != 0 ? fuzz_scenario(&input, facts) : 0;
    size_t record_count = head & RECORDS_MASK;
    if (record_count > RECORDS_MAX) record_count = RECORDS_MAX;
    for (size_t index = 0; index < (shape & FACTS_MASK); index++) fuzz_money_fact(&input, &facts[fact_count++]);
    for (size_t index = 0; index < record_count; index++) fuzz_session_record(&input, &records[index]);
    if ((head & KIT_MARK) == KIT_MARK) run_kit(&input, fact_count, record_count);
    else run_direct(&input, fact_count, record_count);
    return 0;
}
