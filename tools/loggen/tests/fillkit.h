#ifndef TOOLS_LOGGEN_TESTS_FILLKIT_H
#define TOOLS_LOGGEN_TESTS_FILLKIT_H

#include "ctest/ctest.h"
#include "tools/loggen/tests/loggenkit.h"

enum { FILLKIT_SHARDS = 15, FILLKIT_STAGES_MAX = 8 };

typedef struct fillkit_cap {
    uint32_t shard;
    const char *name;
    const char *line;
    const char *key;
    uint32_t value;
    const char *refusal;
    uint32_t refusals;
    const char *source;
} fillkit_cap;

typedef struct fillkit_shard {
    const char *const *stages;
    size_t stage_count;
} fillkit_shard;

extern const fillkit_cap fillkit_caps[];
extern const size_t fillkit_cap_count;
extern const fillkit_shard fillkit_shards[FILLKIT_SHARDS];

void fillkit_run_shard(ctest_t *test, uint32_t shard);
uint32_t fillkit_count_calls(uint32_t shard, const char *form);

#endif
