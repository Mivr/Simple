#ifndef LIB_RT_EVHOST_EVHOST_H
#define LIB_RT_EVHOST_EVHOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evinbox/evinbox.h"
#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evwire/evwire.h"
#include "lib/rt/rawfile/rawfile.h"

enum { EVHOST_NONE = 0xFFFF, EVHOST_MAX_GROUP_STEPS = 4096, EVHOST_LOCK_DEADLINE = 1 };

enum { EVHOST_MAX_WAIT_KINDS = 16, EVHOST_WAIT_MS = 1000, EVHOST_WAIT_BYTES = 64 };

typedef enum {
    EVHOST_OK = 0,
    EVHOST_IDLE,
    EVHOST_ARG,
    EVHOST_MEMORY,
    EVHOST_WIRING,
    EVHOST_LOCKED,
    EVHOST_POISONED,
    EVHOST_IO,
    EVHOST_NO_SPACE,
    EVHOST_CORRUPT,
    EVHOST_CATALOG,
    EVHOST_SYSTEMS,
    EVHOST_SEQUENCE,
    EVHOST_LINKS,
    EVHOST_GROUP,
    EVHOST_OUTLET,
    EVHOST_REFUSALS,
    EVHOST_NOT_OPEN,
    EVHOST_NOT_INPUT,
    EVHOST_INVALID,
    EVHOST_FULL,
    EVHOST_LOW_SPACE,
    EVHOST_DAMAGED,
    EVHOST_UNSAVED
} evhost_rc;

typedef struct evhost_delivery {
    uint16_t system;
    bool again;
    ev_head head;
    const unsigned char *payload;
} evhost_delivery;

typedef bool (*evhost_deliver_fn)(void *context, const evhost_delivery *delivery);

typedef const unsigned char *(*evhost_blob_fn)(void *context, const unsigned char *hash, uint32_t *bytes);

typedef struct evhost_outlet {
    void *context;
    evhost_deliver_fn deliver;
} evhost_outlet;

typedef struct evhost_memory {
    unsigned char *bytes;
    size_t size;
} evhost_memory;

typedef struct evhost_wait_kind {
    uint16_t system;
    uint16_t kind;
} evhost_wait_kind;

typedef struct evhost_config {
    const ev_application *application;
    ports_kfs_t files;
    core_str_t file_name;
    ports_lock_t lock;
    core_str_t lock_key;
    ports_wall_t wall;
    ports_random_t random;
    evhost_outlet outlet;
    rawfile_guard *guard;
    evplan_tables tables;
    evhost_memory memory;
    void *scratch;
    uint32_t scratch_bytes;
    uint32_t group_bytes;
    uint32_t window_bytes;
    uint32_t block_bytes;
    uint16_t group_steps;
    uint16_t refusal_limit;
    uint64_t reserve_bytes;
    bool check_states;
    const evhost_wait_kind *wait_kinds;
    uint16_t wait_kind_count;
} evhost_config;

typedef struct evhost_report {
    evhost_rc result;
    evwire_report wiring;
    rawfile_rc file;
    evlink_rc links;
    uint16_t system;
    uint64_t seq;
    uint64_t offset;
    uint64_t records;
    uint64_t torn_bytes;
    uint64_t redelivered;
    uint64_t free_bytes;
    bool saved;
    uint64_t saved_at;
} evhost_report;

typedef struct evhost_input {
    uint16_t system;
    uint16_t kind;
    uint32_t len;
    const void *payload;
} evhost_input;

typedef struct evhost_ran {
    uint32_t steps;
    uint32_t records;
    uint32_t bytes;
    uint32_t refused;
    uint32_t outlets;
} evhost_ran;

typedef struct evhost_waits {
    int64_t stamp_us;
    unsigned char bytes[EVHOST_WAIT_BYTES];
    uint32_t len;
    uint16_t kind;
    bool held;
    bool due;
} evhost_waits;

typedef struct evhost {
    evhost_config config;
    evplan plan;
    rawfile file;
    evlink links;
    evinbox inboxes[EV_MAX_SYSTEMS];
    uint64_t next_seq[EV_MAX_SYSTEMS];
    unsigned char *area;
    uint32_t area_cap;
    uint32_t group_limit;
    unsigned char *spare_window;
    uint64_t floor_bytes;
    uint64_t step_mark;
    uint64_t push_mark;
    uint64_t free_bytes;
    evhost_blob_fn blobs;
    void *blob_context;
    uint16_t last_system;
    uint16_t refusals;
    bool open;
    bool delivering;
    bool starting;
    bool flushing;
    evhost_waits waits[EV_MAX_SYSTEMS];
} evhost;

size_t evhost_memory_bytes(const evhost_config *config);
uint64_t evhost_drain_bytes(const evhost_config *config);
void evhost_set_blobs(evhost *host, evhost_blob_fn window, void *context);
evhost_rc evhost_open(evhost *host, const evhost_config *config, evhost_report *report);
evhost_rc evhost_push(evhost *host, const evhost_input *input);
evhost_rc evhost_run(evhost *host, evhost_ran *ran);
void evhost_close(evhost *host);
bool evhost_is_open(const evhost *host);
bool evhost_has_input(const evhost *host);
uint64_t evhost_starts(const evhost *host);
uint64_t evhost_next_seq(const evhost *host, uint16_t system);
uint64_t evhost_synced_end(const evhost *host);
uint16_t evhost_selector(const evhost *host, uint16_t system, const char *name);
const void *evhost_state(const evhost *host, uint16_t system, uint16_t selector, uint32_t *bytes);

typedef struct evhost_space {
    uint64_t free_bytes;
    uint64_t step_mark;
    uint64_t push_mark;
} evhost_space;

bool evhost_space_read(const evhost *host, evhost_space *space);

#endif
