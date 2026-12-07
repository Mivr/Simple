#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_view/tests/counts_view_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 64, TAIL_CAP = 300, MODEL_CAP = 160 };

typedef struct fuzz_case {
    counts_answered answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool agree;
    bool reserved_set;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static const int64_t extremes[] = {0, 1, -1, 5000, -5000, 5001, -5001, INT32_MAX, INT32_MIN, INT64_MAX, INT64_MIN, UINT32_MAX};

static int64_t pick(uint8_t selector, int64_t raw) {
    if (selector < sizeof extremes / sizeof extremes[0]) return extremes[selector];
    return raw;
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    int64_t total = 0;
    int64_t counter = 0;
    int64_t amount = 0;
    memset(current, 0, sizeof *current);
    memcpy(&current->answered.call, data, sizeof current->answered.call);
    memcpy(&total, data + 32, sizeof total);
    memcpy(&counter, data + 40, sizeof counter);
    memcpy(&amount, data + 48, sizeof amount);
    current->answered.total = pick(data[56], total);
    current->answered.counter = (uint32_t)pick(data[57], counter);
    current->answered.amount = (int32_t)pick(data[58], amount);
    current->answered.outcome = data[59] % 4u == 0u ? data[60] : (uint8_t)(1u + data[60] % COUNTS_OUTCOME_BROKEN);
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    current->agree = (data[61] & 1u) == 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[62] | (data[63] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
    current->answered.call.ticket.reserved = 0;
    memset(current->answered.reserved, 0, sizeof current->answered.reserved);
    current->reserved_set = (data[61] & 2u) != 0u;
    if (current->reserved_set) current->answered.reserved[data[62] % sizeof current->answered.reserved] = 1;
}

static uint32_t model_text(const fuzz_case *current, char *text, bool *is_error) {
    const counts_answered *answered = &current->answered;
    long long total = answered->total;
    long long amount = answered->amount;
    unsigned counter = answered->counter;
    *is_error = true;
    if (!current->agree || answered->outcome == 0u || answered->outcome >= COUNTS_OUTCOME_BROKEN)
        return (uint32_t)snprintf(text, MODEL_CAP, "Refused: the counter could not be read or changed.\n");
    if (answered->outcome == COUNTS_OUTCOME_ADDED) {
        *is_error = false;
        return (uint32_t)snprintf(text, MODEL_CAP, "Counter %u is now %lld (changed by %lld).\n", counter, total, amount);
    }
    if (answered->outcome == COUNTS_OUTCOME_SHOWN) {
        *is_error = false;
        return (uint32_t)snprintf(text, MODEL_CAP, "Counter %u is %lld.\n", counter, total);
    }
    return (uint32_t)snprintf(text, MODEL_CAP, "Refused: counter %u is %lld; adding %lld would leave -5000 to 5000.\n", counter,
                              total, amount);
}

static bool reply_agrees(const fuzz_case *current, const unsigned char *payload, uint32_t bytes) {
    char text[MODEL_CAP];
    view_bench_reply reply = {.conn = current->answered.call.ticket.conn};
    core_str_t shown = {.ptr = text};
    if (current->agree && current->answered.outcome == COUNTS_OUTCOME_BAD_ARGUMENTS) {
        reply.is_error = true;
        shown = (core_str_t){.ptr = (const char *)current->tail, .len = current->tail_bytes};
    } else {
        shown.len = model_text(current, text, &reply.is_error);
    }
    return counts_view_bench_payload_sized(payload, bytes, &reply, shown);
}

static void check_direct(const fuzz_case *current) {
    static view_bench_book book;
    counts_view_bench_direct(&current->answered, (const char *)current->tail, current->tail_bytes, &book);
    require(book.reserves == 1u && book.commits == 1u && book.reserved_kind == COUNTS_CALL_REPLY);
    require(reply_agrees(current, book.bytes, book.reserved_bytes));
}

static void check_kit_refused(const fuzz_case *current) {
    static unsigned char sent[COUNTS_ANSWERED_BYTES + TAIL_CAP];
    memcpy(sent, &current->answered, COUNTS_ANSWERED_BYTES);
    memcpy(sent + COUNTS_ANSWERED_BYTES, current->tail, current->tail_bytes);
    require(counts_view_bench_open());
    require(view_bench_deliver_stored(sent, COUNTS_ANSWERED_BYTES + current->tail_bytes) == EVTEST_INVALID);
    require(evtest_output_count(counts_view_bench_get()) == 0u);
}

static void check_kit(const fuzz_case *current) {
    ev_head head;
    const unsigned char *payload = NULL;
    static unsigned char sent[COUNTS_ANSWERED_BYTES + TAIL_CAP];
    memcpy(sent, &current->answered, COUNTS_ANSWERED_BYTES);
    memcpy(sent + COUNTS_ANSWERED_BYTES, current->tail, current->tail_bytes);
    require(counts_view_bench_open());
    require(view_bench_deliver_stored(sent, COUNTS_ANSWERED_BYTES + current->tail_bytes) == EVTEST_OK);
    require(evtest_output_count(counts_view_bench_get()) == 1u);
    require(evtest_output(counts_view_bench_get(), 0, &head, &payload) && head.kind == COUNTS_CALL_REPLY);
    require(reply_agrees(current, payload, head.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    start_case(&current, data, size);
    check_direct(&current);
    if (current.agree && current.reserved_set) check_kit_refused(&current);
    if (current.agree && !current.reserved_set) check_kit(&current);
    return 0;
}
