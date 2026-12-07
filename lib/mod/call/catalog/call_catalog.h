#ifndef LIB_MOD_CALL_CATALOG_CALL_CATALOG_H
#define LIB_MOD_CALL_CATALOG_CALL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { CALL_ADDRESS_BYTES = 4, CALL_TICKET_BYTES = 16, CALL_REQUEST_BYTES = 32, CALL_REPLY_BYTES = 16 };

enum {
    CALL_ARGS_MAX = 65472,
    CALL_REPLY_MAX = 65488,
    CALL_SYSTEM_MAX = 16,
    CALL_SLOT_MAX = 5,
    CALL_TOOL_MAX = 159
};

enum { CALL_CALLER_PERSON = 1, CALL_CALLER_READER = 2, CALL_CALLER_LOGGED = 3 };

typedef struct call_address {
    uint16_t system;
    uint16_t slot;
} call_address;

typedef struct call_ticket {
    uint64_t conn;
    uint32_t person;
    uint16_t tool;
    uint8_t caller;
    uint8_t reserved;
} call_ticket;

typedef struct call_request {
    call_ticket ticket;
    uint64_t starts;
    call_address address;
    uint32_t args_bytes;
} call_request;

typedef struct call_reply {
    uint64_t conn;
    uint8_t is_error;
    uint8_t overflow;
    uint16_t rows;
    uint32_t bytes;
} call_reply;

_Static_assert(sizeof(call_address) == CALL_ADDRESS_BYTES, "call_address is 4 bytes");
_Static_assert(offsetof(call_address, system) == 0, "call_address.system is at 0");
_Static_assert(offsetof(call_address, slot) == 2, "call_address.slot is at 2");

_Static_assert(sizeof(call_ticket) == CALL_TICKET_BYTES, "call_ticket is 16 bytes");
_Static_assert(offsetof(call_ticket, conn) == 0, "call_ticket.conn is at 0");
_Static_assert(offsetof(call_ticket, person) == 8, "call_ticket.person is at 8");
_Static_assert(offsetof(call_ticket, tool) == 12, "call_ticket.tool is at 12");
_Static_assert(offsetof(call_ticket, caller) == 14, "call_ticket.caller is at 14");
_Static_assert(offsetof(call_ticket, reserved) == 15, "call_ticket.reserved is at 15");

_Static_assert(sizeof(call_request) == CALL_REQUEST_BYTES, "call_request is 32 bytes");
_Static_assert(offsetof(call_request, ticket) == 0, "call_request.ticket is at 0");
_Static_assert(offsetof(call_request, ticket.conn) == 0, "call_request.ticket.conn is at 0");
_Static_assert(offsetof(call_request, ticket.person) == 8, "call_request.ticket.person is at 8");
_Static_assert(offsetof(call_request, ticket.tool) == 12, "call_request.ticket.tool is at 12");
_Static_assert(offsetof(call_request, ticket.caller) == 14, "call_request.ticket.caller is at 14");
_Static_assert(offsetof(call_request, ticket.reserved) == 15, "call_request.ticket.reserved is at 15");
_Static_assert(offsetof(call_request, starts) == 16, "call_request.starts is at 16");
_Static_assert(offsetof(call_request, address) == 24, "call_request.address is at 24");
_Static_assert(offsetof(call_request, address.system) == 24, "call_request.address.system is at 24");
_Static_assert(offsetof(call_request, address.slot) == 26, "call_request.address.slot is at 26");
_Static_assert(offsetof(call_request, args_bytes) == 28, "call_request.args_bytes is at 28");

_Static_assert(sizeof(call_reply) == CALL_REPLY_BYTES, "call_reply is 16 bytes");
_Static_assert(offsetof(call_reply, conn) == 0, "call_reply.conn is at 0");
_Static_assert(offsetof(call_reply, is_error) == 8, "call_reply.is_error is at 8");
_Static_assert(offsetof(call_reply, overflow) == 9, "call_reply.overflow is at 9");
_Static_assert(offsetof(call_reply, rows) == 10, "call_reply.rows is at 10");
_Static_assert(offsetof(call_reply, bytes) == 12, "call_reply.bytes is at 12");

extern const ev_entry call_request_1_entry;
extern const ev_entry call_request_2_entry;
extern const ev_entry call_request_3_entry;
extern const ev_entry call_request_4_entry;
extern const ev_entry call_request_5_entry;
extern const ev_entry call_request_6_entry;
extern const ev_entry call_request_7_entry;
extern const ev_entry call_request_8_entry;
extern const ev_entry call_request_9_entry;
extern const ev_entry call_request_10_entry;
extern const ev_entry call_request_11_entry;
extern const ev_entry call_request_12_entry;
extern const ev_entry call_request_13_entry;
extern const ev_entry call_request_14_entry;
extern const ev_entry call_request_15_entry;
extern const ev_entry call_request_16_entry;
extern const ev_entry call_asked_entry;
extern const ev_entry call_reply_entry;
extern const ev_catalog call_library;

#endif
