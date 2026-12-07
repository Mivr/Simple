#ifndef LIB_RT_EVHOST_TESTS_KIT_H
#define LIB_RT_EVHOST_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evhost/tests/pair.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_GROUP_BYTES = RAWFILE_MIN_GROUP_BYTES,
    KIT_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    KIT_BLOCK_BYTES = 512,
    KIT_GROUP_STEPS = 8,
    KIT_REFUSAL_LIMIT = 4,
    KIT_RECORDS = 1024,
    KIT_SEEN = 512,
    KIT_WALL_SECONDS = 1700000000,
    KIT_WALL_MS = 250,
    KIT_UNKNOWN_BASE = 5000
};

typedef struct kit_record {
    rawfile_type type;
    uint16_t system;
    uint16_t kind;
    uint32_t size;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
    uint64_t offset;
    uint64_t group;
    uint64_t value;
    rawfile_origin origin;
} kit_record;

typedef struct kit_seen {
    uint16_t system;
    bool again;
    uint16_t kind;
    uint64_t seq;
    int64_t time_us;
    uint64_t value;
    uint64_t synced_end;
    uint64_t fsyncs;
    uint64_t starts;
    uint64_t next_seq;
    uint64_t file_end;
    uint16_t selector;
    bool open;
    bool starting;
    bool states_folded;
} kit_seen;

typedef struct kit_driver {
    kit_seen seen[KIT_SEEN];
    uint32_t count;
    uint32_t refuse_at;
    bool push_unknown;
    bool run_and_close;
    bool check_states;
    bool damage_inbox;
    evhost_rc pushed;
    evhost_rc ran_inside;
    uint32_t effects;
    uint32_t unknowns;
} kit_driver;

typedef struct kit_model {
    desk_tally front;
    work_sum back;
    audit_seen audit;
    uint64_t next_seq[EV_MAX_SYSTEMS];
} kit_model;

typedef struct kit_tear {
    uint32_t appends;
    uint64_t free_claimed;
} kit_tear;

extern kit_tear kit_tearing;
extern evhost kit_host;
extern evhost kit_second;
extern kit_driver kit_outlet;
extern simfs_t kit_fs;
extern simclock_t kit_clock;
extern rawfile_guard kit_guard;
extern kit_record kit_records[KIT_RECORDS];

void kit_reset(void);
evhost_config kit_config(const ev_application *application);
evhost_config kit_second_config(const ev_application *application);
evhost_rc kit_open(const evhost_config *config, evhost_report *report);
evhost_rc kit_open_app(const ev_application *application);
evhost_rc kit_ask(uint64_t value, uint16_t act);
evhost_rc kit_ask_tail(uint64_t value, uint16_t act, const unsigned char *tail, uint16_t bytes);
evhost_rc kit_job(uint64_t value);
evhost_rc kit_drain(uint32_t *groups);
uint32_t kit_walk(void);
uint32_t kit_walk_on(rawfile_cursor *cursor, uint32_t count);
bool kit_keep_world(void);
bool kit_bring_world(void);
uint64_t kit_file_size(void);
bool kit_read_file(unsigned char *into, uint64_t cap, uint64_t *size);
bool kit_write_file(const unsigned char *bytes, uint64_t size);
void kit_fold_model(uint32_t count, kit_model *model);
bool kit_states_match(void);
bool kit_states_match_count(uint32_t count);
bool kit_in_file(uint32_t count, uint16_t system, uint64_t seq);
uint32_t kit_count_kind(uint32_t count, uint16_t system, uint16_t kind);
bool kit_lock_held(void);
rawfile_rc kit_craft_import(void);
rawfile_rc kit_craft_event(uint16_t number, uint16_t kind, uint64_t seq, uint64_t value);
void kit_clear_outlet(void);
void kit_process_died(void);
evhost_input kit_input(uint16_t system, uint16_t kind, const void *payload, uint32_t len);

#endif
