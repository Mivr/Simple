#ifndef LIB_RT_EVHOST_TESTS_FUZZ_MODEL_H
#define LIB_RT_EVHOST_TESTS_FUZZ_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/tests/kit.h"

enum { MODEL_SYSTEMS = 2, MODEL_QUEUE = 16, MODEL_STEPS = 64, MODEL_GROUPS = 72 };

typedef struct model_input {
    uint16_t kind;
    uint32_t len;
    uint64_t value;
    uint32_t offset;
    uint32_t bytes;
} model_input;

typedef struct model_queue {
    model_input slot;
    int64_t stamp_us;
    bool held;
    bool due;
    bool inbox_next;
    model_input inbox[MODEL_QUEUE];
    uint32_t count;
    uint32_t first;
    uint32_t end;
} model_queue;

typedef struct model_link {
    uint16_t kind;
    uint16_t origin_system;
    uint64_t origin_seq;
} model_link;

typedef struct model_links {
    model_link items[KIT_RECORDS];
    uint32_t first;
    uint32_t count;
} model_links;

typedef struct model_step {
    uint16_t system;
    uint16_t kind;
    bool routed;
    bool refused;
    uint32_t size;
    uint32_t bytes;
    uint64_t value;
    rawfile_origin origin;
} model_step;

typedef struct model_group {
    model_step steps[MODEL_STEPS];
    uint32_t count;
    uint32_t next;
    uint32_t first_record;
    uint32_t end_record;
} model_group;

typedef struct model_seen {
    model_group groups[MODEL_GROUPS];
    uint32_t count;
    bool walked;
} model_seen;

typedef struct fuzz_model {
    evhost_config config;
    model_queue queues[MODEL_SYSTEMS];
    model_links links[MODEL_SYSTEMS];
    uint32_t records;
    uint32_t refusals;
    uint16_t systems;
    uint16_t last_system;
    bool open;
} fuzz_model;

typedef struct model_fill {
    fuzz_model *model;
    model_group *group;
    uint64_t cap;
    uint64_t used;
    uint32_t steps;
    bool full;
    bool refused;
    bool late;
    bool flushing;
} model_fill;

extern fuzz_model fuzz_host_model;

void model_require(bool holds);
bool model_marks_hold(const evhost_config *config);
uint64_t model_drain_bytes(const evhost_config *config);
int64_t model_wall_us(void);
bool model_waited(int64_t stamp_us, int64_t now_us);
void model_opened(fuzz_model *model, const evhost_config *config);
void model_lost(fuzz_model *model);
void model_push(fuzz_model *model, const evhost_input *input, evhost_rc result);
bool model_ready(fuzz_model *model, bool flushing);
bool model_any_held(const fuzz_model *model);
void model_take_input(fuzz_model *model, uint16_t system);
void model_fill_group(model_fill *fill);
void model_observe(fuzz_model *model, model_seen *seen);
void model_matches_host(const fuzz_model *model);
void model_rebuild_links(fuzz_model *model, uint32_t count);
evhost_rc model_run(fuzz_model *model);
void model_close(fuzz_model *model, bool faulty);

#endif
