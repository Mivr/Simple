#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/front/notify/notify_ask/tests/notify_ask_bench.h"
#include "systems/front/notify/notify_ask/tests/notify_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, RECORD_BYTES = 96, TITLE_BYTES = 8 };

static const int64_t extremes[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, INT64_MAX - 1, INT64_MAX};
static const uint32_t counts[] = {0, 1, 2, 17, 1000, 2047, 2048, 2049, UINT32_MAX};
static const uint16_t raised_kinds[] = {NOTIFY_KIND_INVOICE_UNPAID, NOTIFY_KIND_LABOUR_FINDING,
                                        NOTIFY_KIND_CLOSED_CHANGED, 0x0600, 0x1006, 0xFFFF};
static const char internal_failure[] = "notifications are not available.";

static char json[MODEL_JSON_CAP];
static bench_sink sink;
static model_expect want;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint64_t pick_of(uint64_t *state, uint64_t count) {
    return next_random(state) % count;
}

static int64_t extreme_of(uint64_t *state) {
    return extremes[pick_of(state, sizeof extremes / sizeof extremes[0])];
}

static void fold_opened(uint64_t *state) {
    unsigned char record[RECORD_BYTES] = {0};
    notify_opened opened = {.kind = raised_kinds[pick_of(state, sizeof raised_kinds / sizeof raised_kinds[0])],
                            .title_bytes = (uint16_t)(pick_of(state, 4) == 0 ? next_random(state) : TITLE_BYTES),
                            .night = (int32_t)extreme_of(state), .amount_cents = extreme_of(state)};
    uint64_t subject = next_random(state);
    memcpy(opened.subject, &subject, sizeof subject);
    if (pick_of(state, 2) == 0) opened.night = (int32_t)pick_of(state, 30000);
    memcpy(record, &opened, sizeof opened);
    memcpy(record + sizeof opened, "Stored!!", TITLE_BYTES);
    (void)notify_ask_bench_fold(NOTIFY_OPENED, record, (uint32_t)(sizeof opened + pick_of(state, TITLE_BYTES + 2u)),
                         extreme_of(state));
}

static void fold_done(uint64_t *state) {
    unsigned char record[RECORD_BYTES] = {0};
    notify_done done = {.notification = (uint32_t)(pick_of(state, 2) == 0 ? next_random(state) : pick_of(state, 4)),
                        .person = (uint32_t)next_random(state), .note_bytes = (uint16_t)pick_of(state, 4)};
    memcpy(record, &done, sizeof done);
    memcpy(record + sizeof done, "note", 4);
    (void)notify_ask_bench_fold(NOTIFY_DONE, record, (uint32_t)(sizeof done + pick_of(state, 6)), extreme_of(state));
}

static void fold_counted(uint64_t *state) {
    unsigned char record[RECORD_BYTES];
    for (size_t place = 0; place < sizeof record; place++) record[place] = (unsigned char)next_random(state);
    if (pick_of(state, 2) == 0) {
        (void)notify_ask_bench_fold(NOTIFY_REJECTED, record, NOTIFY_REJECTED_BYTES, extreme_of(state));
        return;
    }
    (void)notify_ask_bench_fold(NOTIFY_REFUSED, record, NOTIFY_REFUSED_BYTES, extreme_of(state));
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    memcpy(&state, data + 24, sizeof state);
    require(notify_ask_bench_open());
    for (uint8_t record = 0; record < stored; record++) {
        uint64_t choice = pick_of(&state, 4);
        if (choice < 2u) fold_opened(&state);
        else if (choice == 2u) fold_done(&state);
        else fold_counted(&state);
    }
    if ((data[14] & 3u) == 0u) ask_bench_list()->n_records = counts[data[13] % (sizeof counts / sizeof counts[0])];
    if ((data[14] & 12u) == 0u) ask_bench_list()->n_records = (uint32_t)next_random(&state);
}

enum { SPOIL_NONE = 0, SPOIL_TOOL, SPOIL_LENGTH, SPOIL_SCRATCH, SPOIL_UNBOUND, SPOIL_RESERVED, SPOIL_ADDRESS, SPOILS };

static void spoil(uint8_t how, call_request *prefix, bench_scene *scene) {
    if (how == SPOIL_TOOL) prefix->ticket.tool = (uint16_t)(NOTIFY_ASK_TOOLS + prefix->ticket.tool);
    if (how == SPOIL_LENGTH) prefix->args_bytes += scene->tail_bytes % 2u == 0u ? 1u : (uint32_t)-1;
    if (how == SPOIL_SCRATCH) scene->scratch_bytes = sizeof(notify_ask_scratch) - 1u;
    if (how == SPOIL_UNBOUND) scene->without_list = true;
    if (how == SPOIL_RESERVED) prefix->ticket.reserved = 1;
    if (how == SPOIL_ADDRESS) prefix->address.slot = NOTIFY_SCOPE;
}

static bool refused_for_arguments(void) {
    notify_answered answered;
    if (want.kind != NOTIFY_ANSWERED) return false;
    memcpy(&answered, want.payload, sizeof answered);
    return answered.outcome == NOTIFY_OUTCOME_BAD_ARGUMENTS;
}

static void expect_broken(const call_request *prefix) {
    static const char text[] = "notifications are not available.";
    notify_answered answered = {.call = *prefix, .outcome = NOTIFY_OUTCOME_REFUSED, .text_bytes = sizeof text - 1u};
    want.kind = NOTIFY_ANSWERED;
    want.bytes = (uint32_t)(sizeof answered + sizeof text - 1u);
    memset(want.payload, 0, sizeof want.payload);
    memcpy(want.payload, &answered, sizeof answered);
    memcpy(want.payload + sizeof answered, text, sizeof text - 1u);
}

static void expect_spoiled(uint8_t how, const model_call *call, const call_request *prefix) {
    uint32_t listed = how == SPOIL_UNBOUND ? NOTIFY_CAP : ask_bench_list()->n_records;
    notify_ask_model_expect_of(call, prefix, listed, &want);
    if (how == SPOIL_TOOL || how == SPOIL_LENGTH || how == SPOIL_SCRATCH) expect_broken(prefix);
    if (how == SPOIL_UNBOUND && !refused_for_arguments()) expect_broken(prefix);
}

static void run_structured(const uint8_t *data) {
    model_call call;
    bench_scene scene = ask_bench_scene("");
    call_request prefix;
    uint8_t how = data[11] % 4u == 0u ? (uint8_t)(data[11] / 4u % SPOILS) : SPOIL_NONE;
    notify_ask_model_choose(&call, data[1], data + 2);
    scene.tail = (const unsigned char *)json;
    scene.tail_bytes = notify_ask_model_json(&call, json, sizeof json);
    scene.time_us = extremes[data[12] % (sizeof extremes / sizeof extremes[0])];
    prefix = notify_ask_bench_call(call.tool, scene.tail_bytes);
    spoil(how, &prefix, &scene);
    ask_bench_run(&scene, &prefix, &sink);
    require(sink.invalid == 0u && sink.commits == sink.reserves);
    if (how == SPOIL_RESERVED || how == SPOIL_ADDRESS) {
        require(sink.reserves == 0u);
        return;
    }
    expect_spoiled(how, &call, &prefix);
    require(sink.commits == 1u && sink.kinds[0] == want.kind && sink.lengths[0] == want.bytes);
    require(memcmp(sink.bytes[0], want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call, uint16_t system) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system == system && call->address.slot == MCP_SCOPE;
}

static bool broken_expected(const call_request *call, const bench_scene *scene) {
    if (scene->scratch_bytes < sizeof(notify_ask_scratch)) return true;
    return call->ticket.tool >= NOTIFY_ASK_TOOLS || call->args_bytes != scene->tail_bytes;
}

static void check_answered(const call_request *call, const bench_scene *scene) {
    notify_answered answered;
    const unsigned char *text = sink.bytes[0] + sizeof answered;
    memcpy(&answered, sink.bytes[0], sizeof answered);
    require(memcmp(&answered.call, call, sizeof *call) == 0 && answered.text_bytes == sink.lengths[0] - sizeof answered);
    require(memchr(text, '\n', answered.text_bytes) == NULL);
    if (answered.outcome == NOTIFY_OUTCOME_REFUSED) {
        require(answered.text_bytes == strlen(internal_failure) && memcmp(text, internal_failure, answered.text_bytes) == 0);
        return;
    }
    require(!broken_expected(call, scene));
    require(answered.outcome == NOTIFY_OUTCOME_BAD_ARGUMENTS || answered.outcome == NOTIFY_OUTCOME_READ);
    require(answered.outcome == NOTIFY_OUTCOME_BAD_ARGUMENTS || !scene->without_list);
}

static void check_raw(const call_request *call, const bench_scene *scene) {
    require(sink.invalid == 0u && sink.commits == sink.reserves && sink.commits <= 1u);
    if (!envelope_holds(call, scene->system)) {
        require(sink.reserves == 0u);
        return;
    }
    require(sink.commits == 1u);
    if (sink.kinds[0] == NOTIFY_ANSWERED) {
        check_answered(call, scene);
        return;
    }
    require(sink.kinds[0] == NOTIFY_MARK_DONE && !broken_expected(call, scene) && !scene->without_list);
    require(memcmp(sink.bytes[0], call, sizeof *call) == 0 && call->ticket.tool == NOTIFY_ASK_MARK);
}

static void scene_of(const uint8_t *data, const uint8_t *rest, size_t size, bench_scene *scene) {
    static const uint16_t systems[] = {BENCH_SYSTEM, 1, 0, CALL_SYSTEM_MAX};
    static const uint32_t scratches[] = {sizeof(notify_ask_scratch), sizeof(notify_ask_scratch) - 1u, 0};
    *scene = ask_bench_scene("");
    scene->tail = rest;
    scene->tail_bytes = (uint32_t)(size < RAW_CAP ? size : RAW_CAP);
    if ((data[0] & 0x40u) != 0u) scene->system = systems[data[5] % 4u];
    if ((data[0] & 0x80u) != 0u) scene->scratch_bytes = scratches[data[6] % 3u];
    scene->without_list = (data[7] & 3u) == 0u;
}

static void run_raw(const uint8_t *data, const uint8_t *rest, size_t size) {
    bench_scene scene;
    call_request call;
    scene_of(data, rest, size, &scene);
    call = notify_ask_bench_call((uint16_t)(data[1] % 4u), scene.tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    if ((data[0] & 0x10u) != 0u) call.address = (call_address){.system = data[8], .slot = data[9]};
    ask_bench_run(&scene, &call, &sink);
    check_raw(&call, &scene);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static uint8_t header[HEADER_BYTES];
    size_t given = size < HEADER_BYTES ? size : HEADER_BYTES;
    memset(header, 0, sizeof header);
    if (given > 0u) memcpy(header, data, given);
    prepare(header);
    if ((header[0] & 1u) != 0u) run_structured(header);
    else run_raw(header, data + given, size - given);
    return 0;
}
