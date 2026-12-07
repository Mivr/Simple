#ifndef LIB_MOD_HTTP_CATALOG_HTTP_CATALOG_H
#define LIB_MOD_HTTP_CATALOG_HTTP_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    HTTP_CALLER_CHECK_BYTES = 24,
    HTTP_RECEIVED_BYTES = 56,
    HTTP_REFUSED_BYTES = 48,
    HTTP_CLOSED_BYTES = 16,
    HTTP_SEND_BYTES = 24
};

enum {
    HTTP_PATH_MAX = 256,
    HTTP_KID_MAX = 128,
    HTTP_EMAIL_MAX = 254,
    HTTP_CLAIM_MAX = 254,
    HTTP_HEAD_PARTS_MAX = 3328,
    HTTP_BODY_MAX = 61440,
    HTTP_RECEIVED_TAIL_MAX = 65448,
    HTTP_REFUSED_TAIL_MAX = 384,
    HTTP_SEND_TAIL_MAX = 65480,
    HTTP_STATUS_MAX = 599
};

enum { HTTP_CLOSED_RESERVED_BYTES = 3, HTTP_SEND_RESERVED_BYTES = 3 };

enum {
    HTTP_VERDICT_MAX = 15,
    HTTP_VERDICT_CLASS_MAX = 4,
    HTTP_MODE_MAX = 2,
    HTTP_IDENTITY_MAX = 3,
    HTTP_TIMES_MAX = 3,
    HTTP_VERB_MAX = 8
};

enum { HTTP_HEADER_VERSION = 1, HTTP_HEADER_METHOD = 2, HTTP_HEADER_NAME = 4 };

enum {
    HTTP_REFUSED_FRAME = 1,
    HTTP_REFUSED_UNSYNCED = 2,
    HTTP_REFUSED_FORGED = 3,
    HTTP_REFUSED_ORIGIN = 4,
    HTTP_REFUSED_ENDPOINT = 5
};

enum {
    HTTP_CLOSED_SENT = 1,
    HTTP_CLOSED_SEND_FAILED = 2,
    HTTP_CLOSED_PEER_GONE = 3,
    HTTP_CLOSED_TIMEOUT = 4,
    HTTP_CLOSED_UNKNOWN = 5
};

typedef struct caller_check {
    uint8_t present;
    uint8_t checked;
    uint8_t verdict;
    uint8_t verdict_class;
    uint8_t mode;
    uint8_t identity;
    uint8_t times;
    uint8_t reserved;
    int64_t exp_utc;
    int64_t nbf_utc;
} caller_check;

typedef struct http_received {
    uint64_t conn;
    caller_check check;
    uint16_t path_bytes;
    uint16_t kid_bytes;
    uint16_t email_bytes;
    uint16_t claim_bytes;
    uint16_t version_bytes;
    uint16_t method_bytes;
    uint16_t name_bytes;
    uint8_t verb;
    uint8_t headers;
    uint32_t body_bytes;
    uint32_t reserved_body;
} http_received;

typedef struct http_refused {
    uint64_t conn;
    caller_check check;
    uint16_t path_bytes;
    uint16_t status;
    uint8_t reason;
    uint8_t kid_bytes;
    uint8_t verb;
    uint8_t reserved;
    uint32_t head_bytes;
    uint32_t body_bytes;
} http_refused;

typedef struct http_closed {
    uint64_t conn;
    uint32_t sent;
    uint8_t reason;
    uint8_t reserved[HTTP_CLOSED_RESERVED_BYTES];
} http_closed;

typedef struct http_send {
    uint64_t conn;
    uint32_t offset;
    uint32_t total;
    uint32_t bytes;
    uint8_t last;
    uint8_t reserved[HTTP_SEND_RESERVED_BYTES];
} http_send;

_Static_assert(sizeof(caller_check) == HTTP_CALLER_CHECK_BYTES, "caller_check is 24 bytes");
_Static_assert(offsetof(caller_check, present) == 0, "caller_check.present is at 0");
_Static_assert(offsetof(caller_check, checked) == 1, "caller_check.checked is at 1");
_Static_assert(offsetof(caller_check, verdict) == 2, "caller_check.verdict is at 2");
_Static_assert(offsetof(caller_check, verdict_class) == 3, "caller_check.verdict_class is at 3");
_Static_assert(offsetof(caller_check, mode) == 4, "caller_check.mode is at 4");
_Static_assert(offsetof(caller_check, identity) == 5, "caller_check.identity is at 5");
_Static_assert(offsetof(caller_check, times) == 6, "caller_check.times is at 6");
_Static_assert(offsetof(caller_check, reserved) == 7, "caller_check.reserved is at 7");
_Static_assert(offsetof(caller_check, exp_utc) == 8, "caller_check.exp_utc is at 8");
_Static_assert(offsetof(caller_check, nbf_utc) == 16, "caller_check.nbf_utc is at 16");

_Static_assert(sizeof(http_received) == HTTP_RECEIVED_BYTES, "http.received has a 56-byte fixed part");
_Static_assert(offsetof(http_received, conn) == 0, "http_received.conn is at 0");
_Static_assert(offsetof(http_received, check) == 8, "http_received.check is at 8");
_Static_assert(offsetof(http_received, path_bytes) == 32, "http_received.path_bytes is at 32");
_Static_assert(offsetof(http_received, kid_bytes) == 34, "http_received.kid_bytes is at 34");
_Static_assert(offsetof(http_received, email_bytes) == 36, "http_received.email_bytes is at 36");
_Static_assert(offsetof(http_received, claim_bytes) == 38, "http_received.claim_bytes is at 38");
_Static_assert(offsetof(http_received, version_bytes) == 40, "http_received.version_bytes is at 40");
_Static_assert(offsetof(http_received, method_bytes) == 42, "http_received.method_bytes is at 42");
_Static_assert(offsetof(http_received, name_bytes) == 44, "http_received.name_bytes is at 44");
_Static_assert(offsetof(http_received, verb) == 46, "http_received.verb is at 46");
_Static_assert(offsetof(http_received, headers) == 47, "http_received.headers is at 47");
_Static_assert(offsetof(http_received, body_bytes) == 48, "http_received.body_bytes is at 48");
_Static_assert(offsetof(http_received, reserved_body) == 52, "http_received.reserved_body is at 52");

_Static_assert(sizeof(http_refused) == HTTP_REFUSED_BYTES, "http.refused has a 48-byte fixed part");
_Static_assert(offsetof(http_refused, conn) == 0, "http_refused.conn is at 0");
_Static_assert(offsetof(http_refused, check) == 8, "http_refused.check is at 8");
_Static_assert(offsetof(http_refused, path_bytes) == 32, "http_refused.path_bytes is at 32");
_Static_assert(offsetof(http_refused, status) == 34, "http_refused.status is at 34");
_Static_assert(offsetof(http_refused, reason) == 36, "http_refused.reason is at 36");
_Static_assert(offsetof(http_refused, kid_bytes) == 37, "http_refused.kid_bytes is at 37");
_Static_assert(offsetof(http_refused, verb) == 38, "http_refused.verb is at 38");
_Static_assert(offsetof(http_refused, reserved) == 39, "http_refused.reserved is at 39");
_Static_assert(offsetof(http_refused, head_bytes) == 40, "http_refused.head_bytes is at 40");
_Static_assert(offsetof(http_refused, body_bytes) == 44, "http_refused.body_bytes is at 44");

_Static_assert(sizeof(http_closed) == HTTP_CLOSED_BYTES, "http.closed has a 16-byte fixed part");
_Static_assert(offsetof(http_closed, conn) == 0, "http_closed.conn is at 0");
_Static_assert(offsetof(http_closed, sent) == 8, "http_closed.sent is at 8");
_Static_assert(offsetof(http_closed, reason) == 12, "http_closed.reason is at 12");
_Static_assert(offsetof(http_closed, reserved) == 13, "http_closed.reserved is at 13");
_Static_assert(sizeof(((http_closed *)0)->reserved) == HTTP_CLOSED_RESERVED_BYTES, "http_closed.reserved is 3 bytes");
_Static_assert(sizeof(http_send) == HTTP_SEND_BYTES, "http_send is 24 bytes");
_Static_assert(offsetof(http_send, conn) == 0, "http_send.conn is at 0");
_Static_assert(offsetof(http_send, offset) == 8, "http_send.offset is at 8");
_Static_assert(offsetof(http_send, total) == 12, "http_send.total is at 12");
_Static_assert(offsetof(http_send, bytes) == 16, "http_send.bytes is at 16");
_Static_assert(offsetof(http_send, last) == 20, "http_send.last is at 20");
_Static_assert(offsetof(http_send, reserved) == 21, "http_send.reserved is at 21");
_Static_assert(sizeof(((http_send *)0)->reserved) == HTTP_SEND_RESERVED_BYTES, "http_send.reserved is 3 bytes");

extern const ev_entry http_received_entry;
extern const ev_entry http_refused_entry;
extern const ev_entry http_closed_entry;
extern const ev_entry http_send_entry;
extern const ev_catalog http_library;

#endif
