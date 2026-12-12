#ifndef LIB_RT_EVTEST_EVTEST_H
#define LIB_RT_EVTEST_EVTEST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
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
    EVTEST_OUTPUT,
    EVTEST_NEED
} evtest_rc;

typedef struct evtest_config {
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
    uint16_t system_number;
} evtest_config;

typedef struct evtest_event {
    uint16_t kind;
    uint32_t len;
    const void *payload;
    int64_t time_us;
    bool stored;
} evtest_event;

typedef struct evtest evtest;

typedef struct evtest_need {
    uint32_t seconds;
    bool data_time;
} evtest_need;

typedef evtest_need (*evtest_need_fn)(const evtest *bench, void *context, bool time_known);

typedef struct evtest_need_config {
    evtest_need_fn need;
    void *context;
    const char *wake_selector;
    uint32_t wake_offset;
    uint16_t tick_kind;
    uint16_t wake_kind;
    const uint16_t *cross_kinds;
    uint16_t cross_count;
    uint16_t posters;
} evtest_need_config;

typedef enum {
    EVTEST_NEED_OK = 0,
    EVTEST_NEED_NO_WAKE_BEHIND,
    EVTEST_NEED_WAKE_TOO_LATE,
    EVTEST_NEED_WAKE_UNWANTED,
    EVTEST_NEED_WAKE_MISSING,
    EVTEST_NEED_WAKE_TWICE,
    EVTEST_NEED_WAKE_AFTER,
    EVTEST_NEED_WAKE_FROM,
    EVTEST_NEED_TICK_IDLE
} evtest_need_fault;

typedef struct evtest_need_memory {
    uint64_t snapshot;
    evtest_need_fault fault;
    bool excused;
} evtest_need_memory;

typedef struct evtest_wake_record {
    uint32_t after_s;
    uint32_t from_s;
} evtest_wake_record;

struct evtest {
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
    evtest_need_config need;
    evtest_need_memory memory;
};

evtest_rc evtest_open(evtest *bench, const evtest_config *config, evwire_report *report);
evtest_rc evtest_fold(evtest *bench, const evtest_event *event);
evtest_rc evtest_deliver(evtest *bench, const evtest_event *event);
uint32_t evtest_output_count(const evtest *bench);
bool evtest_output(const evtest *bench, uint32_t index, ev_head *head, const unsigned char **payload);
ev_refusal evtest_refusal(const evtest *bench);
const void *evtest_state(const evtest *bench, const char *selector, uint32_t *bytes);
uint64_t evtest_next_seq(const evtest *bench);

typedef struct evtest_kit_config {
    unsigned char *journal;
    uint32_t journal_bytes;
    uint32_t step_bytes;
    const ev_kind_ref *inputs;
    uint16_t input_count;
    evstep_blob_fn blobs;
    void *blob_context;
    const evtest_need_config *need;
} evtest_kit_config;

typedef struct evtest_refusal_info {
    ev_refusal reason;
    uint16_t instance;
    uint16_t kind;
    uint16_t emit_kind;
    uint64_t at_seq;
    const char *module;
} evtest_refusal_info;

typedef struct evtest_expect {
    uint16_t kind;
    uint32_t len;
    const void *payload;
} evtest_expect;

typedef struct evtest_kit {
    evtest bench;
    evtest_kit_config extra;
    uint32_t journal_used;
    evtest_refusal_info refusal;
    bool spoiled;
    uint32_t delivered_crc;
    uint32_t delivered_len;
    uint16_t delivered_kind;
    uint8_t delivered_reserved[6];
} evtest_kit;

evtest_rc evtest_kit_open(evtest_kit *kit, const evtest_config *config, const evtest_kit_config *extra,
                          evwire_report *report);
evtest_rc evtest_kit_fold(evtest_kit *kit, const evtest_event *event);
evtest_rc evtest_kit_preset(evtest_kit *kit, const char *selector, const void *bytes, uint32_t len);
evtest_rc evtest_kit_deliver(evtest_kit *kit, const evtest_event *event);
evtest_rc evtest_kit_step(evtest_kit *kit, const evtest_event *event);
evtest_rc evtest_kit_fold_outputs(evtest_kit *kit);
evtest_rc evtest_kit_refold(evtest_kit *kit);
evtest_refusal_info evtest_kit_refusal(const evtest_kit *kit);
bool evtest_kit_spoiled(const evtest_kit *kit);
bool evtest_output_is(const evtest *bench, uint32_t index, const evtest_expect *expected);
bool evtest_only_output(const evtest *bench, const evtest_expect *expected);
evtest_rc evtest_kit_start(evtest_kit *kit, uint64_t starts, int64_t time_us);
evtest_rc evtest_kit_fold_delivery(evtest_kit *kit, const evtest_event *event);
bool evtest_outputs_caused_by(const evtest *bench, uint64_t cause, int64_t time_us);
evtest_need_fault evtest_kit_need_fault(const evtest_kit *kit);
uint32_t evtest_wake_count(const evtest *bench);
bool evtest_wake(const evtest *bench, uint32_t index, evtest_wake_record *wake);

#endif
