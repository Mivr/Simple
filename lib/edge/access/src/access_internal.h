#ifndef LIB_EDGE_ACCESS_SRC_ACCESS_INTERNAL_H
#define LIB_EDGE_ACCESS_SRC_ACCESS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/edge/access/access.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "lib/fmt/httproute/httproute.h"
#include "lib/fmt/httpsrv/httpsrv.h"
#include "lib/mod/http/catalog/http_catalog.h"

enum { EDGE_MODE_ENFORCE = 1, EDGE_MODE_LOG = 2 };

enum { EDGE_IDENTITY_EMAIL = 1, EDGE_IDENTITY_READER = 2, EDGE_IDENTITY_OTHER = 3 };

enum {
    EDGE_STATUS_BAD_REQUEST = 400,
    EDGE_STATUS_FORBIDDEN = 403,
    EDGE_STATUS_TOO_LARGE = 413,
    EDGE_STATUS_HEAD_TOO_LARGE = 431,
    EDGE_STATUS_FAILED = 500,
    EDGE_STATUS_UNSYNCED = 503
};

enum {
    EDGE_TAIL_ROOM = 768,
    EDGE_ALIGN = 16,
    EDGE_RESULT_ROOM = 544,
    EDGE_CLAIM_CAP = HTTP_CLAIM_MAX + 1,
    EDGE_CLAIM_ROOM = 256,
    EDGE_SCRATCH_AT = EDGE_RESULT_ROOM,
    EDGE_CLAIM_AT = EDGE_SCRATCH_AT + EDGETOKEN_SCRATCH_BYTES,
    EDGE_WORK_BYTES = EDGE_CLAIM_AT + EDGE_CLAIM_ROOM,
    EDGE_MEMORY_BYTES = EDGE_TAIL_ROOM + EDGE_ALIGN - 1 + EDGE_WORK_BYTES
};

_Static_assert(sizeof(edgetoken_result_t) <= EDGE_RESULT_ROOM, "the check's result fits its room");
_Static_assert(EDGE_RESULT_ROOM % EDGE_ALIGN == 0, "the token scratch stays aligned to 16");
_Static_assert(EDGE_CLAIM_CAP <= EDGE_CLAIM_ROOM, "the unchecked claim fits its room");
_Static_assert(sizeof(httpsrv_req_t) <= EDGE_WORK_BYTES, "the parsed request fits the work area");
_Static_assert(HTTP_RECEIVED_BYTES + HTTP_PATH_MAX + HTTP_KID_MAX + HTTP_EMAIL_MAX <= EDGE_TAIL_ROOM,
               "the parts written before the work area is wiped lie below it");
_Static_assert(HTTP_REFUSED_BYTES + HTTP_PATH_MAX + HTTP_KID_MAX <= EDGE_TAIL_ROOM, "a refusal lies below the work area");
_Static_assert(HTTP_EMAIL_MAX == HTTP_CLAIM_MAX, "an email and a claim have one cap");
_Static_assert(EDGETOKEN_EMAIL_BYTES == HTTP_EMAIL_MAX + 1, "the checked email fits its part");
_Static_assert(KEYSET_KID_BYTES == HTTP_KID_MAX, "the kid fits its part");
_Static_assert(EDGE_HEADERS_MAX == HTTP_HEAD_PARTS_MAX, "the three MCP header values share one cap");
_Static_assert(EDGE_PATH_MAX == HTTP_PATH_MAX, "the stored path has one cap");
_Static_assert(EDGE_BODY_MAX == HTTP_BODY_MAX, "the stored body has one cap");
_Static_assert(EDGE_ORIGINS == HTTPROUTE_ORIGINS_MAX, "the origin list has one cap");
_Static_assert(HTTP_RECEIVED_BYTES + HTTP_PATH_MAX + HTTP_KID_MAX + HTTP_EMAIL_MAX + HTTP_HEAD_PARTS_MAX +
                       HTTP_BODY_MAX <= UINT16_MAX,
               "the largest event the edge writes fits 64 KiB");

typedef enum edge_framing { EDGE_FRAMED = 0, EDGE_UNFRAMED, EDGE_INCOMPLETE } edge_framing;

typedef struct edge_request {
    core_str_t path;
    core_str_t token;
    core_str_t origin;
    core_str_t version;
    core_str_t method;
    core_str_t name;
    core_str_t body;
    uint32_t head_bytes;
    uint32_t body_bytes;
    uint16_t status;
    uint8_t verb;
    uint8_t framing;
} edge_request;

typedef struct edge_decision {
    caller_check check;
    core_str_t kid;
    core_str_t email;
    core_str_t claim;
    uint16_t status;
    uint8_t reason;
    uint8_t reserved[5];
} edge_decision;

typedef struct edge_work {
    unsigned char *base;
    edgetoken_result_t *result;
    unsigned char *scratch;
    char *claim;
    size_t used;
} edge_work;

typedef struct edge_job {
    const edge_access_config *config;
    edge_frame *frame;
    edge_out *out;
    uint64_t conn;
    edge_work work;
    edge_request request;
    edge_decision decision;
} edge_job;

bool edge_memory_ok(const edge_frame *frame, const edge_out *out);
void edge_work_open(edge_job *job);
void edge_work_wipe(edge_job *job);
void edge_frame_wipe(edge_frame *frame);

void edge_frame_request(edge_job *job);
uint32_t edge_head_bytes(const unsigned char *bytes, uint32_t len);

void edge_decide(edge_job *job);
void edge_check_token(edge_job *job);
void edge_take_claim(edge_job *job);

edge_rc edge_write_received(edge_job *job);
edge_rc edge_write_refused(edge_job *job);
edge_rc edge_write_failed(edge_job *job);

#endif
