#ifndef LIB_MOD_OUTCALL_CATALOG_OUTCALL_CATALOG_H
#define LIB_MOD_OUTCALL_CATALOG_OUTCALL_CATALOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    OUTCALL_WANT_BYTES = 72, OUTCALL_GO_BYTES = 96, OUTCALL_RESULT_BYTES = 72, OUTCALL_DONE_BYTES = 72,
    OUTCALL_REQUEST_BYTES = 64, OUTCALL_ANSWERED_BYTES = 104
};

enum {
    OUTCALL_ARG_BYTES = 56, OUTCALL_DONE_ARG_BYTES = 48, OUTCALL_HASH_BYTES = 32, OUTCALL_TAIL_MAX = 65440,
    OUTCALL_ANSWERED_TAIL_MAX = 65400, OUTCALL_METHOD_MAX = 16, OUTCALL_HOST_MAX = 253,
    OUTCALL_ANSWER_MAX = 1048576, OUTCALL_BUDGET_MAX_MS = 15000, OUTCALL_ATTEMPTS_MAX = 8, OUTCALL_STATUS_MAX = 599,
    OUTCALL_RETRY_AFTER_MAX = 3600, OUTCALL_CAPTURED_MAX = 4, OUTCALL_PLAIN_MAX = 4, OUTCALL_PLAIN_TEXT_MAX = 256,
    OUTCALL_PLAIN_STATE_MAX = 3
};

enum { OUTCALL_OUTCOME_MAX = 10, OUTCALL_DRIVER_OUTCOME_MAX = 9 };

enum {
    OUTCALL_OUTCOME_OK = 0, OUTCALL_OUTCOME_REFUSED = 1, OUTCALL_OUTCOME_UNREACHABLE = 2, OUTCALL_OUTCOME_TIMEOUT = 3,
    OUTCALL_OUTCOME_BAD_ANSWER = 4, OUTCALL_OUTCOME_TOO_LARGE = 5, OUTCALL_OUTCOME_UNAUTHORIZED = 6,
    OUTCALL_OUTCOME_LIMITED = 7, OUTCALL_OUTCOME_NOT_CONFIGURED = 8, OUTCALL_OUTCOME_UNKNOWN = 9, OUTCALL_OUTCOME_LOST = 10
};

enum {
    OUTCALL_WANT_RESERVED_BYTES = 3, OUTCALL_GO_RESERVED_BYTES = 3, OUTCALL_RESULT_RESERVED_BYTES = 4,
    OUTCALL_REQUEST_RESERVED_BYTES = 7, OUTCALL_ANSWERED_RESERVED_BYTES = 2
};

typedef struct outcall_want {
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    uint32_t budget_ms;
    uint8_t attempts_max;
    uint8_t reserved[OUTCALL_WANT_RESERVED_BYTES];
    uint8_t arg[OUTCALL_ARG_BYTES];
} outcall_want;

typedef struct outcall_go {
    uint64_t starts;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    uint32_t budget_ms;
    uint8_t attempt;
    uint8_t reserved[OUTCALL_GO_RESERVED_BYTES];
    uint8_t arg[OUTCALL_ARG_BYTES];
} outcall_go;

typedef struct outcall_result {
    uint64_t go_seq;
    uint32_t retry_after_s;
    uint32_t commands;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t exchanged;
    uint8_t reserved[OUTCALL_RESULT_RESERVED_BYTES];
    uint8_t done_arg[OUTCALL_DONE_ARG_BYTES];
} outcall_result;

typedef struct outcall_done {
    uint32_t call;
    uint16_t service;
    uint16_t operation;
    uint32_t retry_after_s;
    uint32_t commands;
    uint16_t http_status;
    uint8_t outcome;
    uint8_t attempts;
    uint32_t reserved;
    uint8_t done_arg[OUTCALL_DONE_ARG_BYTES];
} outcall_done;

typedef struct outcall_request {
    uint64_t starts;
    uint64_t go_seq;
    int64_t start_by_us;
    int64_t deadline_us;
    uint32_t budget_ms;
    uint32_t answer_max;
    uint16_t method_bytes;
    uint16_t host_bytes;
    uint16_t path_bytes;
    uint16_t type_bytes;
    uint16_t auth_bytes;
    uint16_t capture_bytes;
    uint32_t body_bytes;
    uint8_t to_blob;
    uint8_t reserved[OUTCALL_REQUEST_RESERVED_BYTES];
} outcall_request;

typedef struct outcall_answered {
    uint64_t go_seq;
    uint32_t retry_after_s;
    uint32_t body_bytes;
    uint32_t captured;
    uint16_t status;
    uint8_t outcome;
    uint8_t in_blob;
    uint8_t exchanged;
    uint8_t plain_count;
    uint8_t plain_state[OUTCALL_PLAIN_MAX];
    uint16_t plain_bytes_1;
    uint16_t plain_bytes_2;
    uint16_t plain_bytes_3;
    uint16_t plain_bytes_4;
    uint8_t reserved[OUTCALL_ANSWERED_RESERVED_BYTES];
    uint64_t plain_number[OUTCALL_PLAIN_MAX];
    uint8_t blob_hash[OUTCALL_HASH_BYTES];
} outcall_answered;

_Static_assert(sizeof(outcall_want) == OUTCALL_WANT_BYTES, "outcall_want is 72 bytes");
_Static_assert(offsetof(outcall_want, call) == 0, "outcall_want.call is at 0");
_Static_assert(offsetof(outcall_want, service) == 4, "outcall_want.service is at 4");
_Static_assert(offsetof(outcall_want, operation) == 6, "outcall_want.operation is at 6");
_Static_assert(offsetof(outcall_want, budget_ms) == 8, "outcall_want.budget_ms is at 8");
_Static_assert(offsetof(outcall_want, attempts_max) == 12, "outcall_want.attempts_max is at 12");
_Static_assert(offsetof(outcall_want, reserved) == 13, "outcall_want.reserved is at 13");
_Static_assert(offsetof(outcall_want, arg) == 16, "outcall_want.arg is at 16");

_Static_assert(sizeof(outcall_go) == OUTCALL_GO_BYTES, "outcall_go is 96 bytes");
_Static_assert(offsetof(outcall_go, starts) == 0, "outcall_go.starts is at 0");
_Static_assert(offsetof(outcall_go, start_by_us) == 8, "outcall_go.start_by_us is at 8");
_Static_assert(offsetof(outcall_go, deadline_us) == 16, "outcall_go.deadline_us is at 16");
_Static_assert(offsetof(outcall_go, call) == 24, "outcall_go.call is at 24");
_Static_assert(offsetof(outcall_go, service) == 28, "outcall_go.service is at 28");
_Static_assert(offsetof(outcall_go, operation) == 30, "outcall_go.operation is at 30");
_Static_assert(offsetof(outcall_go, budget_ms) == 32, "outcall_go.budget_ms is at 32");
_Static_assert(offsetof(outcall_go, attempt) == 36, "outcall_go.attempt is at 36");
_Static_assert(offsetof(outcall_go, reserved) == 37, "outcall_go.reserved is at 37");
_Static_assert(offsetof(outcall_go, arg) == 40, "outcall_go.arg is at 40");

_Static_assert(sizeof(outcall_result) == OUTCALL_RESULT_BYTES, "outcall_result is 72 bytes");
_Static_assert(offsetof(outcall_result, go_seq) == 0, "outcall_result.go_seq is at 0");
_Static_assert(offsetof(outcall_result, retry_after_s) == 8, "outcall_result.retry_after_s is at 8");
_Static_assert(offsetof(outcall_result, commands) == 12, "outcall_result.commands is at 12");
_Static_assert(offsetof(outcall_result, http_status) == 16, "outcall_result.http_status is at 16");
_Static_assert(offsetof(outcall_result, outcome) == 18, "outcall_result.outcome is at 18");
_Static_assert(offsetof(outcall_result, exchanged) == 19, "outcall_result.exchanged is at 19");
_Static_assert(offsetof(outcall_result, reserved) == 20, "outcall_result.reserved is at 20");
_Static_assert(offsetof(outcall_result, done_arg) == 24, "outcall_result.done_arg is at 24");

_Static_assert(sizeof(outcall_done) == OUTCALL_DONE_BYTES, "outcall_done is 72 bytes");
_Static_assert(offsetof(outcall_done, call) == 0, "outcall_done.call is at 0");
_Static_assert(offsetof(outcall_done, service) == 4, "outcall_done.service is at 4");
_Static_assert(offsetof(outcall_done, operation) == 6, "outcall_done.operation is at 6");
_Static_assert(offsetof(outcall_done, retry_after_s) == 8, "outcall_done.retry_after_s is at 8");
_Static_assert(offsetof(outcall_done, commands) == 12, "outcall_done.commands is at 12");
_Static_assert(offsetof(outcall_done, http_status) == 16, "outcall_done.http_status is at 16");
_Static_assert(offsetof(outcall_done, outcome) == 18, "outcall_done.outcome is at 18");
_Static_assert(offsetof(outcall_done, attempts) == 19, "outcall_done.attempts is at 19");
_Static_assert(offsetof(outcall_done, reserved) == 20, "outcall_done.reserved is at 20");
_Static_assert(offsetof(outcall_done, done_arg) == 24, "outcall_done.done_arg is at 24");

_Static_assert(sizeof(outcall_request) == OUTCALL_REQUEST_BYTES, "outcall_request is 64 bytes");
_Static_assert(offsetof(outcall_request, starts) == 0, "outcall_request.starts is at 0");
_Static_assert(offsetof(outcall_request, go_seq) == 8, "outcall_request.go_seq is at 8");
_Static_assert(offsetof(outcall_request, start_by_us) == 16, "outcall_request.start_by_us is at 16");
_Static_assert(offsetof(outcall_request, deadline_us) == 24, "outcall_request.deadline_us is at 24");
_Static_assert(offsetof(outcall_request, budget_ms) == 32, "outcall_request.budget_ms is at 32");
_Static_assert(offsetof(outcall_request, answer_max) == 36, "outcall_request.answer_max is at 36");
_Static_assert(offsetof(outcall_request, method_bytes) == 40, "outcall_request.method_bytes is at 40");
_Static_assert(offsetof(outcall_request, host_bytes) == 42, "outcall_request.host_bytes is at 42");
_Static_assert(offsetof(outcall_request, path_bytes) == 44, "outcall_request.path_bytes is at 44");
_Static_assert(offsetof(outcall_request, type_bytes) == 46, "outcall_request.type_bytes is at 46");
_Static_assert(offsetof(outcall_request, auth_bytes) == 48, "outcall_request.auth_bytes is at 48");
_Static_assert(offsetof(outcall_request, capture_bytes) == 50, "outcall_request.capture_bytes is at 50");
_Static_assert(offsetof(outcall_request, body_bytes) == 52, "outcall_request.body_bytes is at 52");
_Static_assert(offsetof(outcall_request, to_blob) == 56, "outcall_request.to_blob is at 56");
_Static_assert(offsetof(outcall_request, reserved) == 57, "outcall_request.reserved is at 57");

_Static_assert(sizeof(outcall_answered) == OUTCALL_ANSWERED_BYTES, "outcall_answered is 104 bytes");
_Static_assert(offsetof(outcall_answered, go_seq) == 0, "outcall_answered.go_seq is at 0");
_Static_assert(offsetof(outcall_answered, retry_after_s) == 8, "outcall_answered.retry_after_s is at 8");
_Static_assert(offsetof(outcall_answered, body_bytes) == 12, "outcall_answered.body_bytes is at 12");
_Static_assert(offsetof(outcall_answered, captured) == 16, "outcall_answered.captured is at 16");
_Static_assert(offsetof(outcall_answered, status) == 20, "outcall_answered.status is at 20");
_Static_assert(offsetof(outcall_answered, outcome) == 22, "outcall_answered.outcome is at 22");
_Static_assert(offsetof(outcall_answered, in_blob) == 23, "outcall_answered.in_blob is at 23");
_Static_assert(offsetof(outcall_answered, exchanged) == 24, "outcall_answered.exchanged is at 24");
_Static_assert(offsetof(outcall_answered, plain_count) == 25, "outcall_answered.plain_count is at 25");
_Static_assert(offsetof(outcall_answered, plain_state) == 26, "outcall_answered.plain_state is at 26");
_Static_assert(offsetof(outcall_answered, plain_bytes_1) == 30, "outcall_answered.plain_bytes_1 is at 30");
_Static_assert(offsetof(outcall_answered, plain_bytes_2) == 32, "outcall_answered.plain_bytes_2 is at 32");
_Static_assert(offsetof(outcall_answered, plain_bytes_3) == 34, "outcall_answered.plain_bytes_3 is at 34");
_Static_assert(offsetof(outcall_answered, plain_bytes_4) == 36, "outcall_answered.plain_bytes_4 is at 36");
_Static_assert(offsetof(outcall_answered, reserved) == 38, "outcall_answered.reserved is at 38");
_Static_assert(offsetof(outcall_answered, plain_number) == 40, "outcall_answered.plain_number is at 40");
_Static_assert(offsetof(outcall_answered, blob_hash) == 72, "outcall_answered.blob_hash is at 72");

extern const ev_entry outcall_want_entry;
extern const ev_entry outcall_go_entry;
extern const ev_entry outcall_result_entry;
extern const ev_entry outcall_done_entry;
extern const ev_entry outcall_request_entry;
extern const ev_entry outcall_answered_entry;
extern const ev_catalog outcall_library;

#endif
