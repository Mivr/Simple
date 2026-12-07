#ifndef SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_SRC_RESV_CHANGE_GLUE_H
#define SYSTEMS_VENUE_RESERVATIONS_RESV_CHANGE_SRC_RESV_CHANGE_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/reservations/resv_change/resv_change.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

enum { RESV_CHANGE_IDENTITY_BYTES = 16 };

typedef struct resv_change_ask {
    const call_request *call;
    resv_request request;
    uint16_t lengths[RESV_TEXT_FIELDS];
    const unsigned char *tail;
    uint32_t tail_bytes;
} resv_change_ask;

typedef struct resv_change_world {
    const resv_book *book;
    const venue_calendar_calendar *calendar;
} resv_change_world;

typedef struct resv_change_plan {
    resv_view_row row;
    uint8_t event[RESV_CHANGE_IDENTITY_BYTES];
    uint8_t table[RESV_CHANGE_IDENTITY_BYTES];
    uint32_t forget;
    uint32_t change;
    uint8_t reason;
    uint8_t field;
} resv_change_plan;

const resv_book *resv_change_read_book(const ev_view *view);
const venue_calendar_calendar *resv_change_read_calendar(const ev_view *view);

bool resv_change_emit_change_forgotten(ev_out *out, const reservations_forgotten *event);
unsigned char *resv_change_emit_requested(ev_out *out, const reservations_requested *event, uint32_t tail_bytes);
bool resv_change_emit_rejected(ev_out *out, const reservations_rejected *event);
unsigned char *resv_change_emit_answered(ev_out *out, const reservations_answered *event, uint32_t tail_bytes);

void resv_change_on_book(const ev_view *view, const ev_head *head, const reservations_book *event, ev_out *out);
void resv_change_on_update(const ev_view *view, const ev_head *head, const reservations_update *event, ev_out *out);
void resv_change_on_cancel(const ev_view *view, const ev_head *head, const reservations_cancel *event, ev_out *out);
void resv_change_on_reinstate(const ev_view *view, const ev_head *head, const reservations_reinstate *event, ev_out *out);

bool resv_change_call_holds(const call_request *call);
int64_t resv_change_seconds_of(int64_t time_us);
bool resv_change_bytes_zero(const void *bytes, uint32_t count);
bool resv_change_same_identity(const uint8_t *left, const uint8_t *right);
uint16_t resv_change_text_limit(uint8_t field);
uint8_t resv_change_text_mask(const uint16_t *lengths);

void resv_change_ask_book(resv_change_ask *ask, const reservations_book *event);
void resv_change_ask_update(resv_change_ask *ask, const reservations_update *event);
void resv_change_ask_cancel(resv_change_ask *ask, const reservations_cancel *event);
void resv_change_ask_reinstate(resv_change_ask *ask, const reservations_reinstate *event);
void resv_change_ask_start(resv_change_ask *ask, const ev_view *view, const ev_head *head);

uint8_t resv_change_shape_problem(const resv_change_ask *ask);
uint8_t resv_change_value_problem(const resv_change_ask *ask);
uint8_t resv_change_state_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan);
uint8_t resv_change_event_problem(const resv_change_world *world, const resv_change_ask *ask, const resv_change_plan *plan);
uint8_t resv_change_table_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan);
uint8_t resv_change_room_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan);
uint8_t resv_change_text_problem(const resv_book *book, const resv_change_ask *ask, resv_change_plan *plan);

void resv_change_decide(const resv_change_world *world, const resv_change_ask *ask, resv_change_plan *plan);
void resv_change_run(const ev_view *view, const resv_change_ask *ask, ev_out *out);
void resv_change_booking_identity(resv_request *request);
bool resv_change_accept(ev_out *out, const resv_change_ask *ask, const resv_change_plan *plan);
bool resv_change_refuse(ev_out *out, const resv_change_ask *ask, const resv_change_plan *plan);

#endif
