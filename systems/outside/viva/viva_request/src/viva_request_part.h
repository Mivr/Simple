#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_SRC_VIVA_REQUEST_PART_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_SRC_VIVA_REQUEST_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/viva/viva_request/viva_request.h"

enum {
    VIVA_REQUEST_TEXT_BYTES = 256,
    VIVA_REQUEST_PATH_BYTES = 256,
    VIVA_REQUEST_AUTH_BYTES = 128,
    VIVA_REQUEST_CAPTURE_BYTES = 64,
    VIVA_REQUEST_BODY_BYTES = 256
};

typedef struct viva_request_plan {
    viva_arg arg;
    int64_t from_utc;
    int64_t to_utc;
    uint16_t operation;
    uint8_t reserved[6];
} viva_request_plan;

typedef struct viva_request_work {
    core_buf_t text;
    core_buf_t path;
    core_buf_t auth;
    core_buf_t capture;
    core_buf_t body;
    cred_writer writer;
    viva_request_plan plan;
    char text_room[VIVA_REQUEST_TEXT_BYTES];
    char path_room[VIVA_REQUEST_PATH_BYTES];
    char auth_room[VIVA_REQUEST_AUTH_BYTES];
    char capture_room[VIVA_REQUEST_CAPTURE_BYTES];
    char body_room[VIVA_REQUEST_BODY_BYTES];
} viva_request_work;

_Static_assert(sizeof(viva_request_work) <= sizeof(viva_request_scratch), "the work fits the declared scratch");

viva_arg viva_request_arg_of(const outcall_go *event);
bool viva_request_go_valid(const outcall_go *event);
bool viva_request_plan_of(const viva_parse_config *config, const outcall_go *event, viva_request_plan *plan);
bool viva_request_is_search(uint16_t operation);

bool viva_request_path_text(const viva_request_plan *plan, core_buf_t *text);
bool viva_request_body_text(const viva_request_plan *plan, core_buf_t *text);

bool viva_request_templates(viva_request_work *work);
uint32_t viva_request_tail_bytes(const viva_request_work *work);
void viva_request_fixed_of(const viva_request_work *work, const ev_head *head, const outcall_go *event,
                           outcall_request *fixed);
void viva_request_tail_of(const viva_request_work *work, unsigned char *tail);

#endif
