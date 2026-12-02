#include <string.h>

#include "apps/demo/exit/tests/exit.h"

enum {
    SCENARIO_FULL_COUNTER = 3,
    SCENARIO_FULL_AMOUNT = 900,
    SCENARIO_FULL_ASKS = 6,
    SCENARIO_LARGE_AMOUNT = 1500,
    SCENARIO_UNKNOWN_FIRST = 66,
    SCENARIO_UNKNOWN_SECOND = 70,
    SCENARIO_REPEATED = 3,
    SCENARIO_FIRST_RANDOM = 13
};

demo_load_ask exit_scenario[EXIT_ASKS];

demo_load_ask exit_ask_of(uint32_t request, uint32_t counter, int32_t amount) {
    demo_load_ask ask;
    memset(&ask, 0, sizeof ask);
    ask.request = request;
    ask.counter = counter;
    ask.amount = amount;
    ask.label_bytes = (uint16_t)(request % 5u);
    memset(ask.label, 'p', ask.label_bytes);
    return ask;
}

static uint32_t build_prefix(demo_load_ask *asks) {
    uint32_t count = 0;
    for (uint32_t request = 0; request < SCENARIO_FULL_ASKS; request++) {
        asks[count++] = exit_ask_of(request, SCENARIO_FULL_COUNTER, SCENARIO_FULL_AMOUNT);
    }
    asks[count++] = exit_ask_of(6, 0, 100);
    asks[count++] = exit_ask_of(7, 1, SCENARIO_LARGE_AMOUNT);
    asks[count++] = exit_ask_of(8, SCENARIO_UNKNOWN_FIRST, 100);
    asks[count++] = exit_ask_of(9, SCENARIO_UNKNOWN_SECOND, -100);
    for (uint32_t request = 0; request < SCENARIO_REPEATED; request++) asks[count++] = asks[request];
    asks[count++] = exit_ask_of(10, 1, 10);
    asks[count++] = exit_ask_of(11, 2, -20);
    asks[count++] = exit_ask_of(12, 4, 30);
    return count;
}

void exit_scenario_build(void) {
    simrng_t rng;
    uint32_t count = build_prefix(exit_scenario);
    simrng_seed(&rng, EXIT_SCENARIO_SEED);
    for (uint32_t request = SCENARIO_FIRST_RANDOM; count < EXIT_ASKS; request++) {
        demo_load_random(&rng, request, &exit_scenario[count++]);
    }
}
