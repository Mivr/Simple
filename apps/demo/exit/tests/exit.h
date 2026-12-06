#ifndef APPS_DEMO_EXIT_TESTS_EXIT_H
#define APPS_DEMO_EXIT_TESTS_EXIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/app/demo_app.h"
#include "apps/demo/exit/load/demo_load.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_tally/counts/counter/counter.h"

enum {
    EXIT_ASKS = 64,
    EXIT_PREFIX_ASKS = 16,
    EXIT_SCENARIO_SEED = 11,
    EXIT_FILE_SEED = 5,
    EXIT_GROUP_BYTES = 131072,
    EXIT_WINDOW_BYTES = 73728,
    EXIT_BLOCK_BYTES = 4096,
    EXIT_GROUP_STEPS = 8,
    EXIT_REFUSAL_LIMIT = 8,
    EXIT_RESERVE_BYTES = 65536,
    EXIT_STEP_MARK = 338184,
    EXIT_PUSH_MARK = 403720,
    EXIT_RECORDS = 2048,
    EXIT_DELIVERIES = 1024,
    EXIT_PAYLOAD_COPY = 64,
    EXIT_STAND_IN_BASE = 200,
    EXIT_STAND_IN_SLOTS = 56,
    EXIT_NONE = 0xFFFF,
    EXIT_NOT_FOUND = 0x7FFFFFFF,
    EXIT_WALL_SECONDS = 1800000000,
    EXIT_WALL_MS = 100
};

typedef struct exit_record {
    rawfile_type type;
    uint16_t system;
    uint16_t kind;
    uint32_t size;
    uint32_t len;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
    uint64_t offset;
    uint64_t group;
    rawfile_origin origin;
    _Alignas(8) unsigned char payload[EXIT_PAYLOAD_COPY];
} exit_record;

typedef struct exit_delivery {
    uint16_t system;
    uint16_t kind;
    bool again;
    bool opening;
    uint32_t process;
    uint64_t seq;
    int64_t time_us;
    uint64_t synced_end;
    uint64_t fsync_delta;
    uint32_t request;
    uint16_t outcome;
} exit_delivery;

typedef void (*exit_inside_fn)(const evhost_delivery *delivery);

typedef struct exit_driver {
    exit_delivery seen[EXIT_DELIVERIES];
    uint32_t count;
    uint64_t effects[EXIT_DELIVERIES];
    uint32_t effect_count;
    uint32_t unknowns;
    uint32_t process;
    bool opening;
    bool stand_ins;
    uint32_t stand_in_count;
    uint32_t stand_in_failures;
    uint32_t silent_inside;
    exit_inside_fn inside;
    exit_inside_fn before;
    bool dead;
    uint64_t stand_in_answer[EXIT_STAND_IN_SLOTS];
} exit_driver;

typedef struct exit_states {
    desk_book book;
    desk_roster roster;
    roll_label kiosk_label;
    counter_totals totals;
    roll_label tally_label;
    uint64_t next_seq[2];
} exit_states;

typedef struct exit_outcome {
    uint16_t outcome;
    int64_t total;
} exit_outcome;

typedef struct exit_tear {
    uint32_t appends;
    uint32_t arm_at;
    simfs_fault_t first;
    simfs_fault_t second;
    uint64_t fsyncs_at_append[2];
} exit_tear;

extern evhost exit_host;
extern evhost exit_second;
extern exit_driver exit_outlet;
extern exit_tear exit_tearing;
extern simfs_t exit_fs;
extern simclock_t exit_clock;
extern rawfile_guard exit_guard;
extern exit_record exit_records[EXIT_RECORDS];
extern demo_load_ask exit_scenario[EXIT_ASKS];

void exit_reset(void);
evhost_config exit_config(const ev_application *application);
evhost_config exit_second_config(const ev_application *application);
evhost_rc exit_open(const evhost_config *config, evhost_report *report);
evhost_rc exit_open_app(const ev_application *application, evhost_report *report);
void exit_process_died(void);
void exit_snapshot_take(void);
void exit_snapshot_restore(void);
evhost_rc exit_push(const demo_load_ask *ask);
uint32_t exit_push_all(const demo_load_ask *asks, uint32_t count);
evhost_rc exit_run_idle(uint32_t *groups);
void exit_tear_arm(uint32_t append_number, simfs_fault_t first, simfs_fault_t second);
ports_kfs_t exit_files(void);
core_str_t exit_file_name(void);
uint64_t exit_file_size(void);
bool exit_file_read(unsigned char *into, uint64_t cap, uint64_t *size);
bool exit_file_write(const unsigned char *bytes, uint64_t size);
bool exit_lock_free(void);

void exit_scenario_build(void);
demo_load_ask exit_ask_of(uint32_t request, uint32_t counter, int32_t amount);

void exit_driver_clear(void);
evhost_outlet exit_driver_outlet(void);
uint32_t exit_deliveries_of(uint16_t system, uint64_t seq, bool *again_seen);

uint32_t exit_walk(void);
uint32_t exit_find(uint32_t count, uint16_t system, uint64_t seq);
uint32_t exit_root_ask(uint32_t count, uint16_t system, uint64_t seq);
uint32_t exit_count_kind(uint32_t count, uint16_t system, uint16_t kind);
desk_ask exit_ask_payload(const exit_record *record);
desk_answer exit_answer_payload(const exit_record *record);

void exit_model_outcomes(const demo_load_ask *asks, uint32_t count, exit_outcome *outcomes, counter_totals *totals);
void exit_fold(uint32_t count, exit_states *states);
bool exit_host_states(const evhost *host, exit_states *states);
bool exit_replay_states(const evreplay *replay, exit_states *states);
uint32_t exit_states_differ(const exit_states *left, const exit_states *right);

evreplay_rc exit_replay(const ev_application *application, bool fold_only, evreplay_report *report);
evreplay *exit_replayed(void);

#endif
