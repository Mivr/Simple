#ifndef LIB_RT_EVTEST_EVTEST_H
#define LIB_RT_EVTEST_EVTEST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"

enum { EVTEST_MAX_KINDS = 512, EVTEST_MAX_REFS = 1024, EVTEST_MAX_INSTANCES = EV_MAX_INSTANCES + EV_MAX_SHARED };

typedef enum {
    EVTEST_OK = 0,
    EVTEST_ARG,
    EVTEST_MEMORY,
    EVTEST_WIRING,
    EVTEST_UNKNOWN_KIND,
    EVTEST_NOT_HANDLED,
    EVTEST_INVALID,
    EVTEST_REFUSED,
    EVTEST_OUTPUT
} evtest_rc;

typedef struct {
    const char *system_name;
    const ev_subsystem *subsystem;
    const ev_catalog *foreign;
    const ev_instance *shared;
    uint16_t shared_count;
    const char *module;
    unsigned char *area;
    uint32_t area_bytes;
    void *scratch;
    uint32_t scratch_bytes;
} evtest_config;

typedef struct {
    uint16_t kind;
    uint32_t len;
    const void *payload;
    int64_t time_us;
    bool stored;
} evtest_event;

typedef struct {
    evtest_config config;
    ev_system system;
    const ev_system *systems[1];
    ev_application application;
    evplan plan;
    evplan_kind kinds[EVTEST_MAX_KINDS];
    evplan_ref refs[EVTEST_MAX_REFS];
    evplan_instance instances[EVTEST_MAX_INSTANCES];
    uint16_t instance;
    uint64_t next_seq;
    uint32_t outputs;
    uint32_t output_bytes;
    ev_refusal refusal;
} evtest;

evtest_rc evtest_open(evtest *bench, const evtest_config *config, evwire_report *report);
evtest_rc evtest_fold(evtest *bench, const evtest_event *event);
evtest_rc evtest_deliver(evtest *bench, const evtest_event *event);
uint32_t evtest_output_count(const evtest *bench);
bool evtest_output(const evtest *bench, uint32_t index, ev_head *head, const unsigned char **payload);
ev_refusal evtest_refusal(const evtest *bench);
const void *evtest_state(const evtest *bench, const char *selector, uint32_t *bytes);
uint64_t evtest_next_seq(const evtest *bench);

#endif
