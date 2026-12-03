#include <stddef.h>

#include "systems/demo_tally/counts/counts_ask/counts_ask.h"

static const declare_tool counts_ask_rows[] = {
    {.name = "counter_add",
     .title = "Add to a counter",
     .description = "Adds an amount to one of the sample's 64 counters and answers the new total. "
                    "A counter stays from -5000 to 5000; an addition that would leave that range is refused "
                    "and changes nothing.",
     .schema = "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
               "\"description\":\"Which counter, 1 to 64.\"},\"amount\":{\"type\":\"integer\",\"minimum\":-1000,"
               "\"maximum\":1000,\"description\":\"What to add, -1000 to 1000.\"}},\"required\":[\"counter\","
               "\"amount\"],\"additionalProperties\":false}",
     .annotations = 0},
    {.name = "counter_show",
     .title = "Show a counter",
     .description = "Answers the total of one of the sample's 64 counters.",
     .schema = "{\"type\":\"object\",\"properties\":{\"counter\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":64,"
               "\"description\":\"Which counter, 1 to 64.\"}},\"required\":[\"counter\"],"
               "\"additionalProperties\":false}",
     .annotations = DECLARE_READ_ONLY},
};

const declare_table counts_ask_table = {
    .tools = counts_ask_rows,
    .tool_count = sizeof counts_ask_rows / sizeof counts_ask_rows[0],
};
