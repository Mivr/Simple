#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_SRC_ICASH_REQUEST_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_SRC_ICASH_REQUEST_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/icash/icash_request/icash_request.h"

enum {
    ICASH_REQUEST_FIELDS_BYTES = 2048,
    ICASH_REQUEST_BODY_BYTES = 4096,
    ICASH_REQUEST_PATH_BYTES = 128,
    ICASH_REQUEST_CAPTURE_BYTES = 128,
    ICASH_REQUEST_NONCE_BYTES = 24
};

typedef enum {
    ICASH_REQUEST_PLAN_REFUSE = 0,
    ICASH_REQUEST_PLAN_LOGIN,
    ICASH_REQUEST_PLAN_CALL,
    ICASH_REQUEST_PLAN_REPORT,
    ICASH_REQUEST_PLAN_ASK,
    ICASH_REQUEST_PLAN_RETRY
} icash_request_plan;

typedef struct icash_request_work {
    core_buf_t fields;
    core_buf_t body;
    core_buf_t path;
    core_buf_t capture;
    cred_writer writer;
    icash_arg arg;
    int64_t nonce;
    uint16_t operation;
    char nonce_text[ICASH_REQUEST_NONCE_BYTES];
    char fields_room[ICASH_REQUEST_FIELDS_BYTES];
    char body_room[ICASH_REQUEST_BODY_BYTES];
    char path_room[ICASH_REQUEST_PATH_BYTES];
    char capture_room[ICASH_REQUEST_CAPTURE_BYTES];
} icash_request_work;

_Static_assert(sizeof(icash_request_work) <= sizeof(icash_request_scratch), "the work fits the declared scratch");

icash_arg icash_request_arg_of(const outcall_go *event);
bool icash_request_go_valid(const outcall_go *event);
icash_request_plan icash_request_plan_of(const icash_request_session *part, const outcall_go *event);
int64_t icash_request_asked_utc(const uint8_t *arg_bytes);
bool icash_request_is_open(const icash_request_session *part);
uint32_t icash_request_next_call(uint32_t call);
bool icash_request_is_list(uint16_t operation);

bool icash_request_fields_write(icash_request_work *work, const outside_money_money *money);
bool icash_request_push_fields(icash_request_work *work, const outside_money_money *money);
bool icash_request_group_fields(icash_request_work *work, const outside_money_money *money);
void icash_request_form_text(core_buf_t *form, const char *name, core_str_t value);
void icash_request_form_number(core_buf_t *form, const char *name, uint64_t value);
void icash_request_form_signed(core_buf_t *form, const char *name, int64_t value);
void icash_request_form_cents(core_buf_t *form, const char *name, int32_t cents);
void icash_request_form_literal(core_buf_t *form, const char *name, const char *value);

bool icash_request_templates(icash_request_work *work);
uint32_t icash_request_tail_bytes(const icash_request_work *work);
void icash_request_fixed_of(const icash_request_work *work, const ev_head *head, const outcall_go *event,
                            outcall_request *fixed);
void icash_request_tail_of(const icash_request_work *work, unsigned char *tail);

#endif
