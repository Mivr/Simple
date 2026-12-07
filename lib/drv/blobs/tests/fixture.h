#ifndef LIB_DRV_BLOBS_TESTS_FIXTURE_H
#define LIB_DRV_BLOBS_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/blobs/blobs.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { INK = 0, PAD = 1, FIXTURE_SYSTEMS = 2 };

enum {
    KIND_PART = EV_SCOPE_KINDS + 0,
    KIND_CLOSE = EV_SCOPE_KINDS + 1,
    KIND_STORED = EV_SCOPE_KINDS + 2,
    KIND_WRITE = EV_SCOPE_KINDS + 3,
    KIND_SEEN = EV_SCOPE_KINDS + 4,
    OTHER_PART = 2 * EV_SCOPE_KINDS + 0,
    OTHER_CLOSE = 2 * EV_SCOPE_KINDS + 1,
    OTHER_STORED = 2 * EV_SCOPE_KINDS + 2
};

enum {
    INK_INBOX_INPUTS = 4,
    PAD_INBOX_INPUTS = 2,
    FIXTURE_INBOX_BYTES = 1024,
    FIXTURE_STEP_BYTES = EV_MAX_EVENT_BYTES + 4096,
    FIXTURE_WRITE_PARTS = 1,
    FIXTURE_STORED_KEPT = 64,
    FIXTURE_PART_BYTES = 40,
    FIXTURE_WALL_SECONDS = 1800000000,
    RECORD_BYTES = IO_BLOB_PART_BYTES + IO_BLOB_PART_MAX
};

typedef struct fixture_write {
    uint64_t starts;
    uint64_t stream;
    uint64_t seed;
    uint32_t parts;
    uint32_t part_bytes;
} fixture_write;

typedef struct fixture_seen {
    uint64_t stream;
    uint64_t bytes;
    uint64_t sum;
    uint32_t found;
    uint32_t reserved;
} fixture_seen;

typedef struct scribe_state {
    uint64_t starts;
    uint64_t writes;
    uint64_t waiting_stream;
    uint64_t waiting;
    uint64_t ended_at_start;
    uint64_t answered;
    uint64_t stored;
    uint64_t failed;
    io_blob_stored last_stored;
    uint64_t seen;
    fixture_seen last_seen;
} scribe_state;

typedef struct ledger_state {
    uint64_t answers;
    io_blob_stored last_stored;
} ledger_state;

typedef struct fx_moment {
    uint64_t steps;
    uint64_t fsyncs;
    uint32_t queued;
    uint32_t removals;
} fx_moment;

typedef struct fx_record {
    uint16_t system;
    uint16_t kind;
    bool again;
    uint32_t len;
    _Alignas(8) unsigned char bytes[RECORD_BYTES];
} fx_record;

typedef struct fx_outlet_count {
    uint32_t delivered;
    uint32_t again;
} fx_outlet_count;

typedef struct fx_census {
    uint32_t finals;
    uint32_t stagings;
    uint32_t unsound;
} fx_census;

extern const ev_application fixture_application;
extern scribe_state fx_scribe[FIXTURE_SYSTEMS];
extern ledger_state fx_ledger;
extern uint32_t fx_bad_answers;
extern unsigned char fx_stored_hashes[FIXTURE_STORED_KEPT][IO_HASH_BYTES];
extern uint32_t fx_stored_count;

extern blobs fx_store;
extern blobs_windows fx_windows;
extern evhost fx_host;
extern fx_outlet_count fx_outlets;
extern simfs_t fx_blob_fs;
extern simfs_t fx_event_fs;
extern simclock_t blobs_fx_clock;
extern blobs_kinds fx_kinds[BLOBS_KINDS];
extern uint16_t fx_kind_count;
extern uint64_t fx_keep_free;
extern bool fx_check_states;
extern fx_moment fx_staging_removed;
extern uint32_t fx_bad_names;

void fixture_reset_states(void);

void fx_reset(void);
void fx_files_reset(void);
size_t fx_used_storage(simfs_t *files, uint32_t count, uint64_t cap);
void fx_files_save(void);
void fx_files_restore(void);
bool fx_files_same(void);
void fx_save(void);
void fx_restore(void);
bool fx_same(void);
ports_kfs_t fx_blob_port(void);
blobs_config blobs_fx_config(void);
bool fx_start(void);
bool fx_restart(void);
void fx_died(void);
drv fx_port(void);
uint32_t fx_queued(uint16_t system);
bool fx_run(void);
void fx_turn(bool low_space);
void fx_turn_after(uint32_t away_ms, bool low_space);
uint64_t fx_starts(void);
bool fx_one_answer(uint16_t system, uint8_t outcome);
bool fx_answered_once(uint16_t system, uint8_t outcome, uint64_t stream, uint64_t received);

bool fx_deliver(const fx_record *record);
bool fx_part(uint16_t system, uint64_t stream, uint32_t index, uint32_t bytes);
bool fx_close(uint16_t system, uint64_t stream, uint32_t parts, uint64_t bytes);
void fx_part_record(fx_record *record, uint64_t stream, uint32_t index, uint32_t bytes);
void fx_close_record(fx_record *record, uint64_t stream, uint32_t parts, uint64_t bytes);
bool fx_push_write(uint16_t system, uint64_t stream, uint64_t seed, uint32_t parts);

void fx_content(uint64_t stream, uint64_t offset, uint32_t len, unsigned char *into);
void fx_hash(const unsigned char *bytes, uint32_t len, unsigned char *hash);
void fx_stream_hash(uint64_t stream, uint32_t total, unsigned char *hash);
void fx_name_of(const unsigned char *hash, char *name);
bool fx_file_is(const unsigned char *hash, const unsigned char *bytes, uint32_t len);
bool fx_file_exists(const char *name);
bool fx_write_file(const char *name, const unsigned char *bytes, uint32_t len);
fx_census fx_count_files(void);
bool fx_reads_right(const unsigned char *hash, const unsigned char *bytes, uint32_t len);
void fx_fault(simfs_fault_kind_t kind, uint64_t arg);

#endif
