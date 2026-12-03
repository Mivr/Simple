#include <stdint.h>

#include "systems/demo_tally/counts/counts_ask/src/counts_ask_glue.h"

static const char *const counts_ask_add_names[] = {"counter", "amount"};

static const char *const counts_ask_show_names[] = {"counter"};

static const args_keys counts_ask_add_keys = {.names = counts_ask_add_names, .count = 2, .echo = ARGS_ECHO_NONE,
                                              .before = "unknown argument; the arguments are counter and amount",
                                              .after = ""};

static const args_keys counts_ask_show_keys = {.names = counts_ask_show_names, .count = 1, .echo = ARGS_ECHO_NONE,
                                               .before = "unknown argument; the argument is counter", .after = ""};

static const args_field counts_ask_counter_field = {.name = "counter", .missing = "counter is required",
                                                    .wrong = "counter must be an integer from 1 to 64", .bad = NULL,
                                                    .low = 1, .high = COUNTS_COUNTERS};

static const args_field counts_ask_amount_field = {.name = "amount", .missing = "amount is required",
                                                   .wrong = "amount must be an integer from -1000 to 1000", .bad = NULL,
                                                   .low = -COUNTS_AMOUNT_LIMIT, .high = COUNTS_AMOUNT_LIMIT};

void counts_ask_tool_add(const call_request *call, args_reader *reader, ev_out *out) {
    uint64_t counter = 0;
    int64_t amount = 0;
    counts_ask_add request = {.call = *call};
    (void)args_known(reader, &counts_ask_add_keys);
    (void)args_u64(reader, &counts_ask_counter_field, &counter);
    (void)args_i64(reader, &counts_ask_amount_field, &amount);
    if (args_failing(reader)) {
        counts_ask_refuse(call, reader, out);
        return;
    }
    request.counter = (uint32_t)counter;
    request.amount = (int32_t)amount;
    (void)counts_ask_emit_counts_ask_add(out, &request);
}

void counts_ask_tool_show(const call_request *call, args_reader *reader, ev_out *out) {
    uint64_t counter = 0;
    counts_ask_show request = {.call = *call};
    (void)args_known(reader, &counts_ask_show_keys);
    (void)args_u64(reader, &counts_ask_counter_field, &counter);
    if (args_failing(reader)) {
        counts_ask_refuse(call, reader, out);
        return;
    }
    request.counter = (uint32_t)counter;
    (void)counts_ask_emit_counts_ask_show(out, &request);
}
