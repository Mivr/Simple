#ifndef LIB_MOD_MCPSERVE_MCPSERVE_H
#define LIB_MOD_MCPSERVE_MCPSERVE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/mcpwrap/mcpwrap.h"
#include "lib/mod/clock/catalog/clockwake.h"
#include "lib/mod/mcpserve/catalog/mcpserve_catalog.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    MCPSERVE_CALLS_MAX = 4,
    MCPSERVE_ENVELOPE_GROUP = 1,
    MCPSERVE_WAIT_S = 100,
    MCPSERVE_SYSTEMS_SERVED = 12,
    MCPSERVE_PART_BYTES = 65480,
    MCPSERVE_PARTS_MAX = 5,
    MCPSERVE_CALL_RESERVED_BYTES = 5,
    MCPSERVE_ENVELOPE_SLOT_FIRST = 22
};

enum {
    MCPSERVE_ARENA_BYTES = 1048576,
    MCPSERVE_TEXT_BYTES = 32768,
    MCPSERVE_BODY_BYTES = 262144,
    MCPSERVE_ARGS_BYTES = 65536,
    MCPSERVE_ANSWER_BYTES = 262400
};

typedef struct mcpserve_call {
    mcpserve_pending pending;
    uint64_t opened_seq;
    uint64_t envelope_seq;
    uint64_t ask_seq;
    uint32_t person;
    uint32_t left_s;
    uint8_t used;
    uint8_t fresh;
    uint8_t refused;
    uint8_t reserved[MCPSERVE_CALL_RESERVED_BYTES];
    unsigned char tail[MCPSERVE_PENDING_TAIL_MAX];
} mcpserve_call;

typedef struct mcpserve_calls {
    uint64_t starts;
    uint64_t stash_conn;
    uint64_t stash_seq;
    uint32_t ignored;
    uint32_t damaged;
    uint32_t full;
    uint32_t reserved;
    mcpserve_call calls[MCPSERVE_CALLS_MAX];
    uint32_t wake_s;
    uint32_t held_timeouts;
} mcpserve_calls;

typedef struct mcpserve_directory mcpserve_directory;

typedef struct mcpserve_state {
    mcpserve_calls calls;
} mcpserve_state;

typedef struct mcpserve_scratch {
    _Alignas(16) unsigned char arena[MCPSERVE_ARENA_BYTES];
    char text[MCPSERVE_TEXT_BYTES];
    char body[MCPSERVE_BODY_BYTES];
    char args[MCPSERVE_ARGS_BYTES];
    char answer[MCPSERVE_ANSWER_BYTES];
    mcpwrap_server server;
} mcpserve_scratch;

_Static_assert(sizeof(mcpserve_call) == 65544, "a call is 65,544 bytes");
_Static_assert(offsetof(mcpserve_call, opened_seq) == 40, "mcpserve_call.opened_seq is at 40");
_Static_assert(offsetof(mcpserve_call, envelope_seq) == 48, "mcpserve_call.envelope_seq is at 48");
_Static_assert(offsetof(mcpserve_call, ask_seq) == 56, "mcpserve_call.ask_seq is at 56");
_Static_assert(offsetof(mcpserve_call, person) == 64, "mcpserve_call.person is at 64");
_Static_assert(offsetof(mcpserve_call, left_s) == 68, "mcpserve_call.left_s is at 68");
_Static_assert(offsetof(mcpserve_call, used) == 72, "mcpserve_call.used is at 72");
_Static_assert(offsetof(mcpserve_call, fresh) == 73, "mcpserve_call.fresh is at 73");
_Static_assert(offsetof(mcpserve_call, refused) == 74, "mcpserve_call.refused is at 74");
_Static_assert(offsetof(mcpserve_call, tail) == 80, "mcpserve_call.tail is at 80");
_Static_assert(sizeof(mcpserve_calls) == 262224, "the call table is 262,224 bytes");
_Static_assert(offsetof(mcpserve_calls, calls) == 40, "mcpserve_calls.calls is at 40");
_Static_assert(offsetof(mcpserve_calls, wake_s) == 262216, "mcpserve_calls.wake_s is at 262,216");
_Static_assert(offsetof(mcpserve_calls, held_timeouts) == 262220, "mcpserve_calls.held_timeouts is at 262,220");
_Static_assert(sizeof(mcpwrap_server) == 25600, "the server view is 25,600 bytes");
_Static_assert(sizeof(mcpserve_scratch) == 1697024, "the scratch is 1,697,024 bytes");
_Static_assert(MCPSERVE_SYSTEMS_SERVED <= EV_MAX_SYSTEMS, "every served system is a system number");

extern const ev_module mcpserve_module;
extern const clockwake_probe mcpserve_clock_probe;

clockwake_need mcpserve_need(const mcpserve_calls *calls, const mcpserve_directory *emails);
clockwake_need mcpserve_need_view(const ev_view *view, int64_t time_us);

#endif
