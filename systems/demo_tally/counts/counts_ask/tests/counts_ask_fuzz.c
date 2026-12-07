#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/demo_tally/counts/counts_ask/tests/counts_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 56, TAIL_CAP = 400, RAW_CAP = 300 };

typedef struct fuzz_case {
    call_request call;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool stored;
    bool structured;
    uint32_t counter_kind;
    uint32_t amount_kind;
    int64_t counter_value;
    int64_t amount_value;
    uint8_t extra;
} fuzz_case;

static void require(bool holds) {
    if (!holds) abort();
}

static int64_t pick_value(uint8_t selector, int64_t raw) {
    static const int64_t picks[] = {0, 1, 2, 63, 64, 65, -1, 1000, 1001, -1000, -1001, INT64_MAX, INT64_MIN,
                                    UINT32_MAX, (int64_t)UINT32_MAX + 1, 5000};
    if (selector < sizeof picks / sizeof picks[0]) return picks[selector];
    return raw % 2200 - 1100;
}

static void render_member(char *text, size_t capacity, uint32_t kind, int64_t value) {
    if (kind == 1u) snprintf(text, capacity, "%lld", (long long)value);
    else if (kind == 2u) snprintf(text, capacity, "\"%lld\"", (long long)value);
    else if (kind == 3u) snprintf(text, capacity, "null");
    else if (kind == 4u) snprintf(text, capacity, "true");
    else if (kind == 5u) snprintf(text, capacity, "1.5");
    else snprintf(text, capacity, "18446744073709551616");
}

static void append_member(char *json, size_t capacity, const char *name, const char *value) {
    size_t length = strlen(json);
    snprintf(json + length, capacity - length, "%s\"%s\":%s", length > 1u ? "," : "", name, value);
}

static void build_json(fuzz_case *current) {
    static char counter_text[40];
    static char amount_text[40];
    static char json[TAIL_CAP];
    render_member(counter_text, sizeof counter_text, current->counter_kind, current->counter_value);
    render_member(amount_text, sizeof amount_text, current->amount_kind, current->amount_value);
    snprintf(json, sizeof json, "{");
    if (current->extra == 1u) append_member(json, sizeof json, "x", "1");
    if (current->counter_kind != 0u) append_member(json, sizeof json, "counter", counter_text);
    if (current->amount_kind != 0u) append_member(json, sizeof json, "amount", amount_text);
    if (current->extra == 2u) append_member(json, sizeof json, "y", "[1]");
    snprintf(json + strlen(json), sizeof json - strlen(json), "}");
    current->tail_bytes = (uint32_t)strlen(json);
    memcpy(current->tail, json, current->tail_bytes);
}

static void shape_call(fuzz_case *current, const uint8_t *data, bool forced) {
    memcpy(&current->call, data, sizeof current->call);
    if (forced) {
        current->call.ticket.tool = (uint16_t)(current->call.ticket.tool % 4u);
        current->call.ticket.caller = (uint8_t)(1u + current->call.ticket.caller % 3u);
        current->call.ticket.reserved = 0;
        current->call.address.system = (uint16_t)(1u + current->call.address.system % CALL_SYSTEM_MAX);
        current->call.address.slot = (uint16_t)(1u + current->call.address.slot % CALL_SLOT_MAX);
    }
    if ((data[0] & 0x80u) == 0u || forced) current->call.args_bytes = current->tail_bytes;
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    uint8_t flags = data[0];
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    current->stored = (flags & 1u) != 0u;
    current->structured = (flags & 2u) != 0u;
    current->counter_kind = data[1] % 7u;
    current->amount_kind = data[2] % 7u;
    current->extra = data[3] % 3u;
    memcpy(&current->counter_value, data + 8, sizeof current->counter_value);
    memcpy(&current->amount_value, data + 16, sizeof current->amount_value);
    current->counter_value = pick_value(data[4], current->counter_value);
    current->amount_value = pick_value(data[5], current->amount_value);
    if (current->structured) build_json(current);
    else current->tail_bytes = (uint32_t)(rest < RAW_CAP ? rest : RAW_CAP);
    if (!current->structured) memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    shape_call(current, data + 24, (flags & 4u) != 0u || current->structured);
    if ((flags & 8u) != 0u && current->structured) current->call.ticket.tool = (uint16_t)(data[6] % 3u);
}

static bool values_hold(const call_request *call) {
    return call->ticket.tool <= CALL_TOOL_MAX && call->ticket.caller >= 1u && call->ticket.caller <= 3u &&
           call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX && call->args_bytes <= CALL_ARGS_MAX;
}

static bool layout_holds(const fuzz_case *current) {
    return current->call.args_bytes == current->tail_bytes && current->call.ticket.reserved == 0u;
}

static bool integer_in(uint32_t kind, int64_t value, int64_t low, int64_t high) {
    return kind == 1u && value >= low && value <= high;
}

static const char *unknown_text(bool add) {
    if (add) return "unknown argument; the arguments are counter and amount";
    return "unknown argument; the argument is counter";
}

static const char *expected_text(const fuzz_case *current, bool *refused) {
    bool add = current->call.ticket.tool == COUNTS_TOOL_ADD;
    *refused = true;
    if (current->extra != 0u || (!add && current->amount_kind != 0u)) return unknown_text(add);
    if (current->counter_kind == 0u) return "counter is required";
    if (!integer_in(current->counter_kind, current->counter_value, 1, 64)) return "counter must be an integer from 1 to 64";
    if (add && current->amount_kind == 0u) return "amount is required";
    if (add && !integer_in(current->amount_kind, current->amount_value, -1000, 1000)) return "amount must be an integer from -1000 to 1000";
    *refused = false;
    return "";
}

static void check_prefix(const call_request *call, const unsigned char *payload) {
    require(memcmp(call, payload, sizeof *call) == 0);
}

static bool known_text(const unsigned char *text, uint32_t bytes) {
    static const char *const texts[] = {"counter is required", "amount is required",
                                        "counter must be an integer from 1 to 64",
                                        "amount must be an integer from -1000 to 1000",
                                        "unknown argument; the arguments are counter and amount",
                                        "unknown argument; the argument is counter"};
    for (uint32_t index = 0; index < sizeof texts / sizeof texts[0]; index++)
        if (strlen(texts[index]) == bytes && memcmp(texts[index], text, bytes) == 0) return true;
    return false;
}

static void check_answered(const fuzz_case *current, const ev_head *head, const unsigned char *payload, const char *text) {
    static counts_answered answered;
    require(head->len >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    check_prefix(&current->call, payload);
    require(answered.total == 0 && answered.counter == 0 && answered.amount == 0);
    require(answered.outcome == COUNTS_OUTCOME_BAD_ARGUMENTS || answered.outcome == COUNTS_OUTCOME_BROKEN);
    require(head->len == sizeof answered + answered.text_bytes);
    if (answered.outcome == COUNTS_OUTCOME_BROKEN) require(answered.text_bytes == 0u);
    if (answered.outcome == COUNTS_OUTCOME_BAD_ARGUMENTS) require(known_text(payload + sizeof answered, answered.text_bytes));
    if (text != NULL) {
        require(answered.outcome == COUNTS_OUTCOME_BAD_ARGUMENTS);
        require(answered.text_bytes == strlen(text) && memcmp(payload + sizeof answered, text, answered.text_bytes) == 0);
    }
}

static void check_request(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    static counts_ask_add add;
    static counts_ask_show show;
    check_prefix(&current->call, payload);
    if (head->kind == COUNTS_ASK_ADD) {
        require(current->call.ticket.tool == COUNTS_TOOL_ADD && head->len == sizeof add);
        memcpy(&add, payload, sizeof add);
        require(!current->structured || (add.counter == (uint32_t)current->counter_value &&
                                         add.amount == (int32_t)current->amount_value));
    } else {
        require(head->kind == COUNTS_ASK_SHOW && current->call.ticket.tool == COUNTS_TOOL_SHOW && head->len == sizeof show);
        memcpy(&show, payload, sizeof show);
        require(!current->structured || show.counter == (uint32_t)current->counter_value);
        require(show.reserved == 0u);
    }
}

static void check_output(const fuzz_case *current) {
    ev_head head;
    const unsigned char *payload = NULL;
    bool refused = true;
    const char *text = NULL;
    require(evtest_output_count(counts_ask_bench_get()) == 1);
    require(evtest_output(counts_ask_bench_get(), 0, &head, &payload));
    if (current->call.ticket.tool >= COUNTS_TOOL_COUNT) {
        require(head.kind == COUNTS_ANSWERED);
        check_answered(current, &head, payload, NULL);
        return;
    }
    if (current->structured) text = expected_text(current, &refused);
    if (current->structured) require((head.kind == COUNTS_ANSWERED) == refused);
    if (head.kind == COUNTS_ANSWERED) check_answered(current, &head, payload, text);
    else check_request(current, &head, payload);
}

static void run_case(const fuzz_case *current) {
    evtest_rc result = counts_ask_bench_send(&current->call, current->tail, current->tail_bytes, current->stored);
    bool values = values_hold(&current->call);
    bool valid = layout_holds(current) && (current->stored || values);
    require(result == (valid ? EVTEST_OK : EVTEST_INVALID));
    if (!valid) return;
    if (!values) {
        require(evtest_output_count(counts_ask_bench_get()) == 0);
        return;
    }
    check_output(current);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    require(counts_ask_bench_open());
    start_case(&current, data, size);
    run_case(&current);
    return 0;
}
