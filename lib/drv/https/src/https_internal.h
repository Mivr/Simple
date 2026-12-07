#ifndef LIB_DRV_HTTPS_SRC_HTTPS_INTERNAL_H
#define LIB_DRV_HTTPS_SRC_HTTPS_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/drv/https/https.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"

enum {
    HTTPS_START_BY_MS = 5000,
    HTTPS_PATH_REGION = 2 * CRED_PATH_MAX,
    HTTPS_AUTH_REGION = 2 * CRED_AUTHORIZATION_MAX,
    HTTPS_BODY_REGION = 2 * CRED_BODY_MAX,
    HTTPS_NO_ROW = 0xFF,
    HTTPS_ROW_FIELD = 0,
    HTTPS_LINE_BYTES = 400,
    HTTPS_DECIMAL_BYTES = 24
};

_Static_assert(HTTPS_PATH_REGION + HTTPS_AUTH_REGION + HTTPS_BODY_REGION == HTTPS_WORK_BYTES, "work holds the three fills");
_Static_assert(sizeof "https: " + OUTCALL_HOST_MAX + sizeof ": the authorization could not be filled (malformed); last secret asked: " +
                       SECRETS_NAME_MAX - 1u <= HTTPS_LINE_BYTES,
               "the longest operator line and its NUL fit");
_Static_assert(OUTCALL_REQUEST_BYTES + OUTCALL_TAIL_MAX == HTTPS_REQUEST_MAX, "a slot holds the largest request");
_Static_assert(OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX == HTTPS_REQUEST_MAX, "held holds the largest answer");
_Static_assert(HTTPS_INLINE_MAX == OUTCALL_ANSWERED_TAIL_MAX, "an inline body fills the answer's tail");
_Static_assert(HTTPS_BODY_MAX == BLOBS_BYTES_MAX && HTTPS_BODY_MAX == OUTCALL_ANSWER_MAX, "a body fits one blob");
_Static_assert(HTTPS_BUDGET_MAX_MS == OUTCALL_BUDGET_MAX_MS, "the budget caps agree");
_Static_assert(HTTPS_AGAIN == OUTCALL_DRIVER_OUTCOME_MAX, "the driver's outcomes are those of the record");
_Static_assert(HTTPS_SYSTEMS < HTTPS_NO_ROW, "a row index fits a byte");

typedef enum { HTTPS_OUT_PATH = 0, HTTPS_OUT_AUTH, HTTPS_OUT_BODY, HTTPS_OUTPUTS } https_output_kind;

typedef struct https_request {
    outcall_request fixed;
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} https_request;

typedef struct https_output {
    core_buf_t buf;
    cred_filled filled;
    uint32_t forms;
} https_output;

typedef struct https_filled {
    core_str_t outputs[HTTPS_OUTPUTS];
    uint8_t failed;
    uint8_t name_len;
    char name[SECRETS_NAME_MAX];
} https_filled;

typedef struct https_call {
    https *driver;
    https_slot *slot;
    https_request request;
    uint8_t row;
    uint8_t exchanged;
    uint16_t status;
    uint32_t retry_after_s;
} https_call;

bool https_request_read(const unsigned char *bytes, uint32_t len, https_request *request);
uint8_t https_row_of(const https *driver, uint16_t system, uint16_t kind);
uint32_t https_budget_ms(uint32_t budget_ms);
size_t https_capacity(const outcall_request *fixed);

void https_answered(const https_call *call, uint8_t outcome, outcall_answered *fixed);
drv_push_rc https_push(https *driver, uint8_t row, const void *payload, uint32_t len);
drv_push_rc https_push_fixed(https_call *call, uint8_t outcome);
void https_answer(https_call *call, size_t body_len);
void https_answer_captured(https_call *call, size_t body_len);
void https_refuse(https_call *call, size_t body_len);

cred_rc https_fill(https *driver, const https_request *request, https_filled *filled);
bool https_index_finds(const https *driver, core_str_t text);
bool https_plain_finds(const https *driver, const cred_captured *captured);

void https_wipe(void *bytes, size_t len);
void https_line_refused(const https *driver, core_str_t host, size_t bytes);
void https_line_fill(const https *driver, core_str_t host, const https_filled *filled, cred_rc code);
void https_line_capture(const https *driver, core_str_t host, cred_rc code);
void https_line_take(const https *driver, core_str_t host, secrets_rc code);
void https_line_dropped(const https *driver, uint16_t system, uint16_t kind, const char *why);
void https_line_malformed(const https *driver, uint16_t system);

void https_serve(https *driver, https_slot *slot);
void https_exchange_once(https_call *call, const https_filled *filled);

#endif
