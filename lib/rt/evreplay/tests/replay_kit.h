#ifndef LIB_RT_EVREPLAY_TESTS_REPLAY_KIT_H
#define LIB_RT_EVREPLAY_TESTS_REPLAY_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evreplay/evreplay.h"
#include "lib/rt/evreplay/tests/replay_app.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/rawfile/rawfile.h"
#include "lib/sim/simfs/simfs.h"

enum {
    KIT_GROUP_BYTES = RAWFILE_MIN_GROUP_BYTES,
    KIT_SLOT_BYTES = KIT_GROUP_BYTES + RAWFILE_COMMIT_BYTES,
    KIT_WINDOW_BYTES = RAWFILE_MIN_WINDOW_BYTES,
    KIT_KINDS = 32,
    KIT_REFS = 64,
    KIT_INSTANCES = 4,
    KIT_INBOX = 64,
    KIT_PAYLOAD_MAX = 64,
    KIT_FILE_MAX = 262144,
    KIT_MEMORY_BYTES = 2 * KIT_SLOT_BYTES + 3 * KIT_WINDOW_BYTES,
    KIT_BLOB_BYTES = 40
};

typedef enum {
    FAULT_NONE = 0,
    FAULT_DUPLICATE,
    FAULT_SKIP,
    FAULT_PAYLOAD,
    FAULT_TIME,
    FAULT_KIND,
    FAULT_ORIGIN,
    FAULT_SAME_GROUP
} host_fault;

typedef struct kit_ask {
    uint64_t key;
    int32_t amount;
    uint16_t mode;
    uint16_t note_bytes;
    unsigned char note[NOTE_MAX];
} kit_ask;

typedef struct host_setup {
    const ev_application *application;
    host_fault fault;
    bool fault_fired;
    bool time_unknown;
    int64_t clock;
    int64_t clock_step;
    uint32_t group_steps;
    evstep_blob_fn blobs;
    void *blob_context;
} host_setup;

typedef struct kit_wanted {
    rawfile_type type;
    uint16_t system;
    uint16_t kind;
    uint32_t nth;
} kit_wanted;

typedef struct kit_model {
    desk_book book;
    count_totals totals;
    uint64_t next_seq[2];
} kit_model;

bool replay_kit_start(void);
simfs_t *replay_kit_fs(void);
ports_kfs_t kit_port(void);
core_str_t evreplay_kit_name(void);
uint64_t replay_kit_file_size(void);
bool kit_file_bytes(unsigned char *into, uint64_t cap, uint64_t *size);
bool kit_file_replace(const unsigned char *bytes, uint64_t size);
bool kit_file_append(const unsigned char *bytes, uint64_t size);
bool kit_mark_poison(void);
bool kit_mark_exists(void);

host_setup kit_setup(const ev_application *application);
bool host_open(const host_setup *setup);
bool host_push(const kit_ask *ask);
uint32_t host_run(void);
bool host_run_idle(void);
void host_close(void);
bool host_open_skipping(const host_setup *setup, uint16_t target);
uint64_t host_next_seq(uint16_t system);
uint64_t host_synced_end(void);
host_setup *host_live_setup(void);
bool host_cut_step(const kit_ask *ask, bool keep_rest);

bool conv_create(void);
bool conv_reopen(void);
void conv_close(void);
bool conv_event(uint16_t system, uint16_t kind, uint64_t cause, ev_bytes payload);
bool conv_received(uint16_t system, uint16_t kind, const rawfile_origin *origin, ev_bytes payload);
bool conv_body(rawfile_type type, const unsigned char *body, uint32_t bytes);
bool conv_commit(void);
bool conv_end_import(uint16_t systems);
uint64_t conv_offset(void);
uint64_t conv_seq(uint16_t system);

kit_ask kit_ask_of(uint64_t key, int32_t amount, uint16_t mode);
kit_ask kit_blob_ask(uint64_t key);
const unsigned char *kit_blob_hash(void);
const unsigned char *kit_blob_window(void *context, const unsigned char *hash, uint32_t *bytes);
unsigned char *kit_blob_bytes(void);

evreplay_config evreplay_kit_config(const ev_application *application);
evreplay_rc replay_kit_replay(const evreplay_config *config, evreplay_report *report);
evreplay *kit_replayed(void);
unsigned char *kit_memory(void);
rawfile_guard *evreplay_kit_guard(void);
bool kit_model_fold(kit_model *model);
bool evreplay_kit_states_match(const kit_model *model);
bool kit_seal_change(uint64_t offset, unsigned char mask);
bool kit_raw_change(uint64_t offset, unsigned char mask);
bool kit_record_at(uint64_t wanted, uint32_t index, rawfile_record *record, uint64_t *count);
bool kit_find_record(kit_wanted wanted, rawfile_record *record);
ev_bytes kit_bytes(const void *bytes, uint32_t len);

bool kit_clean_file(void);

#endif
