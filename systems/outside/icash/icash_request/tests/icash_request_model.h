#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_MODEL_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum { MODEL_BODY_ROOM = 8192, MODEL_DONE_BYTES = 48 };

typedef enum { MODEL_REFUSE = 0, MODEL_SEND, MODEL_REPORT, MODEL_ASK, MODEL_RETRY } model_kind;

typedef struct model_session {
    int64_t nonce;
    uint32_t login_call;
    int64_t asked_utc;
    bool open;
    bool waiting;
    bool failed;
    uint8_t failure_outcome;
    uint16_t failure_status;
    uint8_t failure_done[MODEL_DONE_BYTES];
} model_session;

typedef struct model_request {
    char body[MODEL_BODY_ROOM];
    size_t len;
    const char *method_name;
    bool blob;
    bool capture;
} model_request;

typedef struct model_writer {
    model_request *request;
    bool overflow;
} model_writer;

void icash_request_model_open(model_session *model);
void icash_request_model_fold(model_session *model, uint16_t kind, const void *payload);
model_kind model_kind_of(const model_session *model, const outcall_go *outgoing);
bool icash_request_model_build(const model_session *model, const outside_money_money *money, const outcall_go *outgoing,
                 model_request *request);
bool icash_request_model_same(const model_session *model, const icash_request_session *session);

void icash_request_model_text(model_writer *writer, const char *value);
void model_number(model_writer *writer, uint64_t value, bool negative);
void model_field_text(model_writer *writer, const char *name, const char *value, size_t len);
void model_field_number(model_writer *writer, const char *name, uint64_t value);
bool icash_request_model_local(int64_t utc, char out[19]);
bool model_fields(model_writer *writer, const outside_money_money *money, uint16_t operation, const icash_arg *arg);

#endif
