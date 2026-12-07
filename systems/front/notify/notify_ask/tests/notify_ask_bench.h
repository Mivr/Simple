#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_TESTS_NOTIFY_ASK_BENCH_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_TESTS_NOTIFY_ASK_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evplan/evplan.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/notify_ask/notify_ask.h"

enum {
    BENCH_SYSTEM = 4,
    BENCH_TAIL_MAX = 65472,
    BENCH_RECORDS = 4,
    BENCH_RECORD_BYTES = NOTIFY_ANSWERED_BYTES + NOTIFY_ANSWERED_TEXT_MAX,
    BENCH_PERSON = 7,
    BENCH_NOW_S = 1796000000
};

typedef struct bench_sink {
    uint16_t kinds[BENCH_RECORDS];
    uint32_t lengths[BENCH_RECORDS];
    unsigned char bytes[BENCH_RECORDS][BENCH_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
    uint32_t invalid;
    uint32_t scratch_bytes;
    bool refusing;
} bench_sink;

typedef struct bench_scene {
    const unsigned char *tail;
    int64_t time_us;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    uint16_t system;
    bool without_list;
    bool refusing;
} bench_scene;

bool notify_ask_bench_open(void);
const evplan *ask_bench_plan(void);
const evplan_instance *ask_bench_instance(const char *name);
alerts_list *ask_bench_list(void);
bool notify_ask_bench_fold(uint16_t kind, const void *payload, uint32_t bytes, int64_t time_us);
bool ask_bench_raise_many(uint32_t count);
bool ask_bench_mark_done(uint32_t notification);

call_request notify_ask_bench_call(uint16_t tool, uint32_t args_bytes);
bench_scene ask_bench_scene(const char *arguments);
void ask_bench_run(const bench_scene *scene, const call_request *call, bench_sink *sink);
const bench_sink *notify_ask_bench_ask(uint16_t tool, const char *arguments);
bool notify_ask_bench_answered_is(const bench_sink *sink, const notify_answered *answered, const char *text);
bool notify_ask_bench_refused(uint16_t tool, const char *arguments, const char *text);
bool notify_ask_bench_broken(uint16_t tool, const char *arguments);
bool notify_ask_bench_read_is(const char *arguments, const notify_answered *answered);
bool ask_bench_marked(const char *arguments, uint32_t notification, const char *note);

#endif
