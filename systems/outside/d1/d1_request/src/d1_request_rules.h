#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_SRC_D1_REQUEST_RULES_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_SRC_D1_REQUEST_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/jw/jw.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/outside/d1/d1_request/d1_request.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    D1_REQUEST_JSON_BYTES = CRED_BODY_MAX + 1,
    D1_REQUEST_LIST_BYTES = 5008,
    D1_REQUEST_TEMPLATE_BYTES = CRED_BODY_MAX + 128,
    D1_REQUEST_PATH_BYTES = 128,
    D1_REQUEST_AUTH_BYTES = 64,
    D1_REQUEST_UUID_ROOM = D1_REQUEST_UUID_TEXT_BYTES + 1,
    D1_REQUEST_UTC_TEXT_BYTES = 20,
    D1_REQUEST_CLOCK_TEXT_BYTES = 5,
    D1_REQUEST_DAY_TEXT_BYTES = 10,
    D1_REQUEST_NO_TOKEN = 0
};

typedef struct d1_request_work {
    json_writer_t writer;
    core_buf_t json;
    core_buf_t list;
    core_buf_t path;
    core_buf_t auth;
    core_buf_t body;
    cred_writer template_writer;
    outside_venue_outbound change;
    d1_arg_change arg;
    size_t token_at;
    uint8_t ids[D1_REQUEST_MISSING_PAGE][D1_ID_BYTES];
    char json_room[D1_REQUEST_JSON_BYTES];
    char list_room[D1_REQUEST_LIST_BYTES];
    char body_room[D1_REQUEST_TEMPLATE_BYTES];
    char path_room[D1_REQUEST_PATH_BYTES];
    char auth_room[D1_REQUEST_AUTH_BYTES];
} d1_request_work;

_Static_assert(sizeof(d1_request_work) <= sizeof(d1_request_scratch), "the work fits the declared scratch");

bool d1_request_go_valid(const outcall_go *event);
bool d1_request_is_change(uint16_t operation);
bool d1_request_change_of(const outside_venue_venue *venue, const uint8_t *arg, outside_venue_outbound *change);

core_str_t d1_request_statement(uint16_t operation, uint8_t kind);

bool d1_request_body_write(d1_request_work *work, const outside_venue_venue *venue, const outcall_go *event);
void d1_request_body_open(d1_request_work *work, core_str_t sql);
bool d1_request_body_close(d1_request_work *work);
bool d1_request_push_params(d1_request_work *work);
void d1_request_param_id(json_writer_t *writer, const uint8_t identity[D1_ID_BYTES]);
void d1_request_param_text(json_writer_t *writer, core_str_t text);
bool d1_request_missing_list(d1_request_work *work, const outside_venue_venue *venue, const d1_arg_missing *arg);

bool d1_request_templates(d1_request_work *work);
uint32_t d1_request_tail_bytes(const d1_request_work *work);
void d1_request_fixed_of(const d1_request_work *work, const ev_head *head, const outcall_go *event,
                         outcall_request *fixed);
void d1_request_tail_of(const d1_request_work *work, unsigned char *tail);

size_t d1_request_uuid_text(const uint8_t identity[D1_ID_BYTES], char out[D1_REQUEST_UUID_ROOM]);
size_t d1_request_utc_text(int64_t utc, char out[D1_REQUEST_UTC_TEXT_BYTES]);
bool d1_request_clock_text(uint16_t minutes, char out[D1_REQUEST_CLOCK_TEXT_BYTES]);
core_str_t d1_request_table_text(const char table[RESERVATIONS_TABLE_BYTES]);
core_str_t d1_request_text_of(const outside_venue_outbound *change, uint8_t field);

#endif
