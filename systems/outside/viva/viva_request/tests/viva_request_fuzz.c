#include <stdlib.h>
#include <string.h>

#include "systems/outside/viva/viva_request/tests/viva_request_direct.h"
#include "systems/outside/viva/viva_request/tests/viva_request_fuzz_input.h"
#include "systems/outside/viva/viva_request/tests/viva_request_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FOLDS_MASK = 3, KIT_MARK = 0xF0, SHORT_MASK = 0x1F, NO_CONFIG = 0x1E };

static model_request expected;
static bench_sent sent;

static void require(bool holds) {
    if (!holds) abort();
}

static bool same(core_str_t got, const char *want) {
    size_t length = strlen(want);
    return got.len == length && (length == 0 || memcmp(got.ptr, want, length) == 0);
}

static void check_fixed(const outcall_go *outgoing) {
    uint32_t budget = outgoing->budget_ms > OUTCALL_BUDGET_MAX_MS ? (uint32_t)OUTCALL_BUDGET_MAX_MS : outgoing->budget_ms;
    require(sent.fixed.starts == outgoing->starts && sent.fixed.start_by_us == outgoing->start_by_us);
    require(sent.fixed.deadline_us == outgoing->deadline_us && sent.fixed.budget_ms == budget);
    require(sent.fixed.answer_max == OUTCALL_ANSWER_MAX);
    require(sent.fixed.to_blob == (expected.to_blob ? 1u : 0u));
    require((sent.fixed.capture_bytes > 0) == expected.captures);
}

static void check_sent(const outcall_go *outgoing) {
    check_fixed(outgoing);
    require(same(sent.parts.method, expected.method) && same(sent.parts.host, expected.host));
    require(same(sent.parts.type, expected.type));
    require(same(sent.path, expected.path) && same(sent.auth, expected.auth) && same(sent.body, expected.body));
    require(!bench_holds(sent.parts.auth.ptr, sent.parts.auth.len, fx_token));
    require(!bench_holds(sent.parts.auth.ptr, sent.parts.auth.len, fx_api_key));
}

static void run_direct(fuzz_input *input) {
    viva_parse_config config = fuzz_config(input);
    outcall_go outgoing = fuzz_go(input);
    direct_setup setup = direct_default();
    uint8_t mark = viva_request_fuzz_byte(input);
    bool short_scratch = (mark & SHORT_MASK) == SHORT_MASK;
    setup.no_config = (mark & SHORT_MASK) == NO_CONFIG;
    setup.time_us = (int64_t)viva_request_fuzz_u64(input);
    if (short_scratch) setup.scratch_bytes = viva_request_module.scratch_bytes - 1;
    direct_set_config(&config);
    require(direct_go(&outgoing, &setup));
    if (short_scratch || !model_build(setup.no_config ? NULL : &config, &outgoing, &expected)) {
        require(viva_request_direct_refused());
        return;
    }
    require(direct_sent(&sent));
    check_sent(&outgoing);
}

static void run_kit(fuzz_input *input, size_t count) {
    viva_parse_config config = fuzz_config(input);
    outcall_go outgoing;
    require(viva_request_bench_open());
    bench_set_config(&config);
    for (size_t index = 0; index < count; index++) {
        outcall_go stored = fuzz_stored_go(input);
        (void)viva_request_bench_fold(VIVA_OUTCALL_GO, &stored, sizeof stored);
    }
    outgoing = fuzz_go(input);
    if (outgoing.budget_ms > OUTCALL_BUDGET_MAX_MS) outgoing.budget_ms = OUTCALL_BUDGET_MAX_MS;
    require(bench_step_go(&outgoing) == EVTEST_OK);
    require(viva_request_bench_outputs() == 1);
    if (!model_build(viva_request_bench_config(), &outgoing, &expected)) {
        require(viva_request_bench_refused());
        return;
    }
    require(bench_sent_of(&sent));
    check_sent(&outgoing);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {.data = data, .size = size, .place = 0};
    uint8_t head = viva_request_fuzz_byte(&input);
    if ((head & KIT_MARK) == KIT_MARK) run_kit(&input, head & FOLDS_MASK);
    else run_direct(&input);
    return 0;
}
