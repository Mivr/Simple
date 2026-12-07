#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_bench.h"

enum { BENCH_LOG_BYTES = 8388608, BENCH_WALK_TICKS = VIVA_PARSE_SLICES_MAX + 4 };

typedef struct taken {
    uint16_t kind;
    uint32_t length;
    uint32_t offset;
    uint64_t seq;
} taken;

static _Alignas(8) unsigned char bench_log[BENCH_LOG_BYTES];
static taken taken_list[BENCH_TAKEN_MAX];
static uint32_t taken_count;
static uint32_t log_used;
static uint32_t last_outputs;

void bench_forget(void) {
    taken_count = 0;
    log_used = 0;
    last_outputs = 0;
}

void bench_no_outputs(void) {
    last_outputs = 0;
}

static void take(const ev_head *head, const unsigned char *payload) {
    if (taken_count >= BENCH_TAKEN_MAX || head->len > BENCH_LOG_BYTES - log_used) return;
    taken_list[taken_count] = (taken){.kind = head->kind, .length = head->len, .offset = log_used, .seq = head->seq};
    memcpy(bench_log + log_used, payload, head->len);
    log_used += (head->len + 7u) & ~7u;
    taken_count++;
}

void bench_take_outputs(void) {
    last_outputs = evtest_output_count(&viva_parse_bench_kit()->bench);
    for (uint32_t index = 0; index < last_outputs; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (evtest_output(&viva_parse_bench_kit()->bench, index, &head, &payload)) take(&head, payload);
    }
}

uint32_t viva_parse_bench_count(uint16_t kind) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < taken_count; index++) found += taken_list[index].kind == kind ? 1u : 0u;
    return found;
}

uint32_t viva_parse_bench_total(void) {
    return taken_count;
}

uint32_t bench_step_outputs(void) {
    return last_outputs;
}

uint16_t bench_kind_at(uint32_t index) {
    return index < taken_count ? taken_list[index].kind : 0;
}

uint64_t bench_seq_at(uint32_t index) {
    return index < taken_count ? taken_list[index].seq : 0;
}

uint32_t viva_parse_bench_find(uint16_t kind, uint32_t nth) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < taken_count; index++) {
        if (taken_list[index].kind == kind && seen++ == nth) return index;
    }
    return BENCH_NONE;
}

const unsigned char *viva_parse_bench_record(uint16_t kind, uint32_t nth, uint32_t *length, uint64_t *seq) {
    uint32_t index = viva_parse_bench_find(kind, nth);
    if (index == BENCH_NONE) return NULL;
    if (length != NULL) *length = taken_list[index].length;
    if (seq != NULL) *seq = taken_list[index].seq;
    return bench_log + taken_list[index].offset;
}

bool bench_take(uint16_t kind, uint32_t nth, void *into, uint32_t bytes) {
    uint32_t length = 0;
    const unsigned char *record = viva_parse_bench_record(kind, nth, &length, NULL);
    if (record == NULL || length != bytes) return false;
    memcpy(into, record, bytes);
    return true;
}

bool bench_take_at(uint32_t index, uint16_t kind, void *into, uint32_t bytes) {
    if (index >= taken_count || taken_list[index].kind != kind || taken_list[index].length != bytes) return false;
    memcpy(into, bench_log + taken_list[index].offset, bytes);
    return true;
}

bool viva_parse_bench_result(outcall_result *result) {
    uint32_t count = viva_parse_bench_count(VIVA_OUTCALL_RESULT);
    const unsigned char *record = count == 0 ? NULL : viva_parse_bench_record(VIVA_OUTCALL_RESULT, count - 1, NULL, NULL);
    if (record == NULL) return false;
    if (result != NULL) memcpy(result, record, sizeof *result);
    return true;
}

uint32_t viva_parse_bench_ticks_until_result(uint32_t most) {
    for (uint32_t ticks = 1; ticks <= most; ticks++) {
        if (viva_parse_bench_tick() != EVTEST_OK) return 0;
        if (viva_parse_bench_result(NULL)) return ticks;
    }
    return 0;
}

bench_parsed viva_parse_bench_finish(uint32_t steps) {
    bench_parsed parsed;
    outcall_result result;
    memset(&parsed, 0, sizeof parsed);
    while (!viva_parse_bench_result(NULL) && steps <= BENCH_WALK_TICKS && bench_walk()->walking != 0) {
        if (viva_parse_bench_tick() != EVTEST_OK) break;
        steps++;
    }
    parsed.steps = steps;
    parsed.ended = viva_parse_bench_result(&result);
    if (!parsed.ended) return parsed;
    parsed.commands = result.commands;
    parsed.retry_after_s = result.retry_after_s;
    parsed.http_status = result.http_status;
    parsed.outcome = result.outcome;
    parsed.exchanged = result.exchanged;
    memcpy(&parsed.done, result.done_arg, sizeof parsed.done);
    return parsed;
}

static bench_parsed failed(void) {
    bench_parsed parsed;
    memset(&parsed, 0, sizeof parsed);
    parsed.outcome = UINT8_MAX;
    return parsed;
}

bench_parsed bench_parse(uint16_t operation, const viva_arg *arg, uint16_t status, core_str_t body) {
    bench_forget();
    if (bench_go(operation, arg) == 0 || bench_answer_blob(status, body) != EVTEST_OK) return failed();
    return viva_parse_bench_finish(1);
}

bench_parsed bench_parse_inline(uint16_t operation, const viva_arg *arg, uint16_t status, core_str_t body) {
    bench_forget();
    if (bench_go(operation, arg) == 0 || viva_parse_bench_answer(status, body) != EVTEST_OK) return failed();
    return viva_parse_bench_finish(1);
}
