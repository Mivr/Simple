#ifndef KIT_H
#define KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"

enum {
    CLUB_BASE_CALENDAR = 0x0100,
    CLUB_BASE_PEOPLE = 0x0200,
    CLUB_BASE_FEEDBACK = 0x0300,
    CLUB_BASE_RESERVATIONS = 0x0400,
    CLUB_BASE_MONEY = 0x0500,
    CLUB_BASE_STAFF = 0x0600,
    CLUB_BASE_POS = 0x0700,
    CLUB_BASE_ICASH = 0x0800,
    CLUB_BASE_D1 = 0x0900,
    CLUB_BASE_ACCESS = 0x0A00,
    CLUB_BASE_NOTIFY = 0x0B00,
    CLUB_BASE_BANK = 0x0C00,
    CLUB_BASE_VIVA = 0x0D00,
    CLUB_BASE_INVOICES = 0x0E00,
    CLUB_BASE_ROOT = 0x0F00,
    CLUB_BASE_BOOKS = 0x1000
};

enum { CLUB_COMMANDS_AT = 0x00, CLUB_FACTS_AT = 0x40, CLUB_SIGNALS_AT = 0x80 };

enum {
    CLUB_SLICE_CALENDAR = 0,
    CLUB_SLICE_PEOPLE = 4,
    CLUB_SLICE_FEEDBACK = 8,
    CLUB_SLICE_RESERVATIONS = 12,
    CLUB_SLICE_MONEY = 16,
    CLUB_SLICE_STAFF = 20,
    CLUB_SLICE_POS = 24,
    CLUB_SLICE_ICASH = 28,
    CLUB_SLICE_D1 = 32,
    CLUB_SLICE_ACCESS = 36,
    CLUB_SLICE_NOTIFY = 40,
    CLUB_SLICE_BANK = 44,
    CLUB_SLICE_VIVA = 48,
    CLUB_SLICE_INVOICES = 52,
    CLUB_SLICE_BOOKS = 56,
    CLUB_SLICE_ROOT = 60,
    CLUB_SLICES_PER_SUBSYSTEM = 4,
    CLUB_SLICE_IDS = 64
};

enum { CLUB_RANK_DOMAIN = 1, CLUB_RANK_SYNC = 2, CLUB_RANK_ROOT = 3 };

enum { CLUB_UTC_OFFSET_S = 7200 };

enum {
    CLUB_TICK = CLUB_BASE_ROOT + CLUB_COMMANDS_AT,
    CLUB_SYNC_NOW,
    CLUB_NET_DONE,
    CLUB_CALLED = CLUB_BASE_ROOT + CLUB_FACTS_AT,
    CLUB_NET_WANTED = CLUB_BASE_ROOT + CLUB_SIGNALS_AT
};

enum { CLUB_ADAPTER_ICASH = 1, CLUB_ADAPTER_D1 = 2, CLUB_ADAPTER_ACCESS = 3, CLUB_ADAPTER_VIVA = 4 };

typedef struct {
    int64_t now_utc;
    uint64_t mono_ms;
} club_tick_t;

typedef struct {
    uint8_t adapter;
    uint8_t reserved[7];
} club_sync_now_t;

enum { CLUB_NET_ARG_BYTES = 56 };

typedef struct {
    uint32_t call;
    uint16_t op;
    uint8_t adapter;
    uint8_t reserved;
    uint32_t deadline_ms;
    uint32_t reserved2;
    uint8_t arg[CLUB_NET_ARG_BYTES];
} club_net_wanted_t;

typedef enum {
    CLUB_NET_OK = 0,
    CLUB_NET_REFUSED,
    CLUB_NET_UNREACHABLE,
    CLUB_NET_TIMEOUT,
    CLUB_NET_BAD_ANSWER,
    CLUB_NET_TOO_LARGE,
    CLUB_NET_UNAUTHORIZED,
    CLUB_NET_LIMITED,
    CLUB_NET_NOT_CONFIGURED
} club_net_outcome_t;

typedef struct {
    uint32_t call;
    uint16_t op;
    uint8_t adapter;
    uint8_t outcome;
    uint16_t http_status;
    uint16_t retry_after_s;
    uint32_t commands;
    int64_t now_utc;
    uint8_t arg[CLUB_NET_ARG_BYTES - 8];
} club_net_done_t;

typedef struct {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
    int64_t now_utc;
} club_called_t;

_Static_assert(sizeof(club_tick_t) == 16, "CLUB_TICK payload is 16 bytes");
_Static_assert(sizeof(club_sync_now_t) == 8, "CLUB_SYNC_NOW payload is 8 bytes");
_Static_assert(sizeof(club_net_wanted_t) == 72, "CLUB_NET_WANTED payload is 72 bytes");
_Static_assert(offsetof(club_net_wanted_t, arg) == 16, "club_net_wanted_t has no implicit padding");
_Static_assert(sizeof(club_net_done_t) == 72, "CLUB_NET_DONE payload is 72 bytes");
_Static_assert(offsetof(club_net_done_t, now_utc) == 16, "club_net_done_t has no implicit padding");
_Static_assert(offsetof(club_net_done_t, arg) == 24, "club_net_done_t has no implicit padding");
_Static_assert(sizeof(club_called_t) == 16, "CLUB_CALLED payload is 16 bytes");

extern const ev_type_t club_root_types[];
extern const size_t club_root_n_types;

typedef struct {
    uint8_t slice;
    size_t bytes;
    rx_fold_fn fn;
    const uint16_t *in;
    uint8_t n_in;
    const char *name;
} club_fold_t;

typedef struct {
    rx_react_fn fn;
    const uint16_t *in;
    uint8_t n_in;
    const uint8_t *reads;
    uint8_t n_reads;
    const uint16_t *emits;
    uint8_t n_emits;
    uint8_t max_emit;
    uint8_t rank;
    const char *name;
} club_reactor_t;

typedef struct {
    const char *name;
    const ev_type_t *types;
    uint16_t n_types;
    const club_fold_t *folds;
    uint8_t n_folds;
    const club_reactor_t *reactors;
    uint8_t n_reactors;
} club_module_t;

typedef struct {
    uint32_t person;
    int64_t now_utc;
} club_call_t;

typedef enum { CLUB_SUBMIT_OK = 0, CLUB_SUBMIT_BAD_COMMAND, CLUB_SUBMIT_TOO_MANY_FACTS, CLUB_SUBMIT_FAILED } club_submit_rc_t;

typedef struct {
    void *ctx;
    club_submit_rc_t (*submit)(void *ctx, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts);
} club_sink_t;

typedef struct {
    void *ctx;
    const void *(*slice)(void *ctx, uint8_t slice);
} club_slices_t;

typedef struct {
    club_slices_t slices;
    club_sink_t sink;
    const club_call_t *call;
} club_env_t;

typedef struct {
    const char *name;
    const mcp_tool_t *tools;
    size_t n_tools;
    size_t ctx_bytes;
    bool (*bind)(void *ctx, const club_env_t *env);
} club_toolset_t;

typedef struct {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t authorization;
    core_str_t body;
} club_request_t;

typedef struct {
    void *ctx;
    core_str_t (*get)(void *ctx, core_str_t key);
} club_config_t;

typedef struct {
    void *ctx;
    bool (*command)(void *ctx, const ev_t *command);
} club_commands_t;

typedef struct {
    int64_t last_ok_utc;
    int64_t last_failure_utc;
    uint32_t waiting_changes;
    uint32_t failed_changes;
    uint8_t last_outcome;
    uint8_t in_flight;
    uint16_t skipped_records;
    uint8_t reserved[4];
} club_sync_status_t;

enum { CLUB_NET_DONE_ARG_BYTES = CLUB_NET_ARG_BYTES - 8 };

typedef struct {
    const char *name;
    uint8_t id;
    uint8_t sync_slice;
    size_t session_bytes;
    bool (*build)(void *session, const club_config_t *config, const club_slices_t *slices,
                  const club_net_wanted_t *wanted, core_buf_t *scratch, club_request_t *request);
    club_net_outcome_t (*parse)(void *session, const club_net_wanted_t *wanted, uint16_t http_status, core_str_t body,
                                core_arena_t *arena, const club_commands_t *out, uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]);
    bool (*status)(const void *sync_slice, club_sync_status_t *out);
} club_adapter_t;

_Static_assert(sizeof(club_sync_status_t) == 32, "club_sync_status_t has no implicit padding");

enum { CLUB_ID_BYTES = 16 };

void club_id_from_u32(uint8_t id[CLUB_ID_BYTES], uint32_t n);
bool club_id_to_u32(const uint8_t id[CLUB_ID_BYTES], uint32_t *n);
bool club_id_from_uuid_text(uint8_t id[CLUB_ID_BYTES], const char *text, size_t len);
size_t club_id_to_uuid_text(const uint8_t id[CLUB_ID_BYTES], char *text, size_t cap);

const void *club_slice(const club_env_t *env, uint8_t slice);
club_submit_rc_t club_submit(const club_env_t *env, const ev_t *command, ev_t *facts, size_t cap, size_t *n_facts);
#endif
