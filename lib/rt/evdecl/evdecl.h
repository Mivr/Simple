#ifndef LIB_RT_EVDECL_EVDECL_H
#define LIB_RT_EVDECL_EVDECL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"

enum {
    EV_SCOPE_RUNTIME = 0,
    EV_SCOPE_FIRST_SUBSYSTEM = 1,
    EV_SCOPE_LAST_SUBSYSTEM = 5,
    EV_SCOPE_FOREIGN = 15,
    EV_SCOPE_COUNT = 16,
    EV_SCOPE_LIBRARY = 16
};

enum {
    EV_MAX_SYSTEMS = 16,
    EV_MAX_SUBSYSTEMS = 5,
    EV_MAX_INSTANCES = 20,
    EV_MAX_SHARED = 8,
    EV_MAX_ENTRIES = 4095,
    EV_MAX_LIBRARIES = 16,
    EV_MAX_HANDLERS = 64,
    EV_MAX_EMITS = 16,
    EV_MAX_MOST = 64,
    EV_MAX_READS = 16,
    EV_MAX_SELECTORS = 8,
    EV_MAX_FOLDS = 64,
    EV_MAX_SLOTS = 64,
    EV_MAX_BINDS = 64,
    EV_MAX_FIELDS = 64,
    EV_MAX_ROUTES = 256,
    EV_MAX_INPUTS = 256,
    EV_MAX_OUTLETS = 256,
    EV_MAX_NAME_BYTES = 47,
    EV_MAX_STEP_BYTES = 16777216,
    EV_MAX_INBOX_BYTES = 67108864,
    EV_MAX_INBOX_INPUTS = 65536,
    EV_MAX_STATE_BYTES = 67108864,
    EV_MAX_SCRATCH_BYTES = 16777216
};

enum {
    EV_RECORD_EVENT_OVERHEAD = 48,
    EV_RECORD_RECEIVED_OVERHEAD = 64,
    EV_STEP_REFUSAL_BYTES = 80,
    EV_INBOX_ENTRY_OVERHEAD = 8
};

enum { EV_KIND_STEP_REFUSED = 0, EV_KIND_STARTED = 1, EV_NO_INSTANCE = 0xFFFF };

typedef enum ev_scalar { EV_U8 = 1, EV_U16, EV_U32, EV_U64, EV_I8, EV_I16, EV_I32, EV_I64, EV_CHAR } ev_scalar;

typedef enum ev_role { EV_PLAIN = 0, EV_RESERVED, EV_TAIL_PART, EV_TAIL_COUNT } ev_role;

typedef enum ev_border { EV_INTERNAL = 1, EV_EXTERNAL } ev_border;

typedef enum ev_use { EV_CONSUMED = 1, EV_RECORDED_ONLY } ev_use;

typedef enum ev_tail_form { EV_TAIL_NONE = 0, EV_TAIL_TEXT, EV_TAIL_RECORDS } ev_tail_form;

typedef enum ev_refusal {
    EV_REFUSED_NONE = 0,
    EV_REFUSED_UNDECLARED_EMIT,
    EV_REFUSED_TOO_MANY_EMITS,
    EV_REFUSED_BAD_LENGTH,
    EV_REFUSED_INVALID_EMIT,
    EV_REFUSED_OPEN_RESERVATION,
    EV_REFUSED_COMMIT_WITHOUT_RESERVE,
    EV_REFUSED_OVER_BUDGET,
    EV_REFUSED_STATE_CHANGED,
    EV_REFUSED_SEAL_BROKEN,
    EV_REFUSED_BLOB_WINDOWS
} ev_refusal;

typedef struct ev_step_refused {
    uint64_t at_seq;
    uint64_t origin_seq;
    uint16_t reason;
    uint16_t module;
    uint16_t kind;
    uint16_t emit_kind;
    uint16_t origin_system;
    uint8_t reserved[6];
} ev_step_refused;

typedef struct ev_started {
    uint64_t starts;
} ev_started;

typedef struct ev_field {
    const char *name;
    ev_scalar scalar;
    ev_role role;
    uint32_t offset;
    uint32_t count;
    bool bounded;
    int64_t low;
    int64_t high;
} ev_field;

typedef struct ev_entry {
    const char *name;
    ev_border border;
    ev_use use;
    uint32_t fixed_bytes;
    const ev_field *fields;
    uint16_t field_count;
    ev_tail_form tail;
    uint32_t tail_max_bytes;
    uint32_t tail_record_bytes;
    const ev_field *tail_fields;
    uint16_t tail_field_count;
} ev_entry;

typedef struct ev_catalog ev_catalog;

struct ev_catalog {
    const char *name;
    uint16_t scope;
    const ev_entry *const *entries;
    uint16_t entry_count;
    const ev_catalog *const *libraries;
    uint16_t library_count;
};

typedef struct ev_emit {
    uint16_t kind;
    uint16_t most;
    const ev_entry *entry;
} ev_emit;

typedef struct ev_handler {
    uint16_t kind;
    uint32_t least;
    const ev_entry *entry;
    ev_handle_fn handle;
    const ev_emit *emits;
    uint16_t emit_count;
} ev_handler;

typedef struct ev_fold {
    uint16_t kind;
    uint32_t least;
    const ev_entry *entry;
    ev_fold_fn fold;
} ev_fold;

typedef struct ev_read {
    const char *selector;
    uint32_t bytes;
} ev_read;

typedef struct ev_selector {
    const char *name;
    uint32_t offset;
    uint32_t bytes;
    const ev_fold *folds;
    uint16_t fold_count;
} ev_selector;

typedef struct ev_module {
    const char *name;
    const ev_handler *handlers;
    uint16_t handler_count;
    const ev_read *reads;
    uint16_t read_count;
    const ev_selector *selectors;
    uint16_t selector_count;
    const ev_entry *const *slots;
    uint16_t slot_count;
    uint32_t state_bytes;
    uint32_t scratch_bytes;
} ev_module;

typedef struct ev_bind {
    uint16_t slot;
    uint16_t kind;
} ev_bind;

typedef struct ev_instance {
    const ev_module *module;
    void *state;
    const void *initial;
    uint32_t state_bytes;
    const ev_bind *binds;
    uint16_t bind_count;
} ev_instance;

typedef struct ev_subsystem {
    const char *name;
    const ev_catalog *catalog;
    const ev_instance *instances;
    uint16_t instance_count;
} ev_subsystem;

typedef struct ev_kind_ref {
    uint16_t kind;
    const ev_entry *entry;
} ev_kind_ref;

typedef struct ev_system {
    const char *name;
    const ev_subsystem *subsystems;
    uint16_t subsystem_count;
    const ev_catalog *foreign;
    const ev_instance *shared;
    uint16_t shared_count;
    const ev_kind_ref *inputs;
    uint16_t input_count;
    const ev_kind_ref *outlets;
    uint16_t outlet_count;
    uint32_t step_bytes;
    uint32_t inbox_bytes;
    uint32_t inbox_inputs;
} ev_system;

typedef struct ev_route {
    uint16_t from;
    uint16_t from_kind;
    uint16_t into;
    uint16_t into_kind;
    const ev_entry *entry;
    bool backfill;
} ev_route;

typedef struct ev_application {
    const char *name;
    const ev_system *const *systems;
    uint16_t system_count;
    const ev_route *routes;
    uint16_t route_count;
} ev_application;

extern const ev_entry ev_rt_step_refused_entry;
extern const ev_entry ev_rt_started_entry;
extern const ev_catalog ev_rt_catalog;

_Static_assert(sizeof(ev_step_refused) == 32, "rt.step_refused has a 32-byte fixed part");
_Static_assert(sizeof(ev_started) == 8, "rt.started has an 8-byte fixed part");
_Static_assert(EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + EV_MAX_ENTRIES - 1 < EV_NO_KIND, "no kind is EV_NO_KIND");
_Static_assert(EV_STEP_REFUSAL_BYTES == EV_RECORD_EVENT_OVERHEAD + 32, "a refusal is one 32-byte event record");

#endif
