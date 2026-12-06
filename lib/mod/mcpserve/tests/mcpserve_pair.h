#ifndef LIB_MOD_MCPSERVE_TESTS_MCPSERVE_PAIR_H
#define LIB_MOD_MCPSERVE_TESTS_MCPSERVE_PAIR_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/mcpserve/tests/mcpserve_bench.h"

enum {
    PAIR_FRONTS = 3,
    PAIR_TABLES = 5,
    PAIR_PATHS = 5,
    PAIR_VERBS = 5,
    PAIR_TIMES = 2,
    PAIR_STORES = 2,
    PAIR_BODIES = 3,
    PAIR_CHOICES = 7,
    PAIR_STATES = 4500
};

typedef struct pair_state {
    uint8_t front;
    uint8_t table;
    uint8_t path;
    uint8_t verb;
    uint8_t time;
    uint8_t stored;
    uint8_t body;
    uint8_t reserved;
} pair_state;

typedef struct pair_outcome {
    uint32_t routed;
    uint32_t served;
    evtest_rc routed_rc;
    evtest_rc served_rc;
} pair_outcome;

bool pair_open(uint8_t front, uint8_t table);
bool pair_deliver(const pair_state *state, pair_outcome *outcome);
bool pair_exactly_one(const pair_state *state);
bool pair_direct_exactly_one(const pair_state *state);
pair_state pair_state_of(const uint8_t *bytes);
pair_state pair_state_at(uint32_t index);

#endif
