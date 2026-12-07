#ifndef SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_SRC_RESERVATIONS_ASK_GLUE_H
#define SYSTEMS_VENUE_RESERVATIONS_RESERVATIONS_ASK_SRC_RESERVATIONS_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"
#include "systems/venue/reservations/reservations_ask/reservations_ask.h"
#include "systems/venue/reservations/resv/resv.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"

typedef struct reservations_ask_run {
    const call_request *call;
    args_reader *reader;
    const resv_book *book;
    const venue_calendar_calendar *calendar;
    ev_out *out;
} reservations_ask_run;

typedef struct reservations_ask_target {
    uint8_t event[RESERVATIONS_ID_BYTES];
    int32_t night;
    uint8_t target;
    uint8_t reserved[3];
} reservations_ask_target;

typedef struct reservations_ask_values {
    args_rc party_given;
    args_rc arrival_given;
    int64_t party;
    uint16_t arrival;
    uint8_t reserved[6];
} reservations_ask_values;

unsigned char *reservations_ask_emit_reservations_book(ev_out *out, const reservations_book *event, uint32_t tail_bytes);
unsigned char *reservations_ask_emit_reservations_update(ev_out *out, const reservations_update *event,
                                                         uint32_t tail_bytes);
unsigned char *reservations_ask_emit_reservations_cancel(ev_out *out, const reservations_cancel *event,
                                                         uint32_t tail_bytes);
bool reservations_ask_emit_reservations_reinstate(ev_out *out, const reservations_reinstate *event);
unsigned char *reservations_ask_emit_reservations_answered(ev_out *out, const reservations_answered *event,
                                                           uint32_t tail_bytes);
const resv_book *reservations_ask_read_book(const ev_view *view);
const venue_calendar_calendar *reservations_ask_read_calendar(const ev_view *view);

void reservations_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void reservations_ask_list(const reservations_ask_run *run);
void reservations_ask_get(const reservations_ask_run *run);
void reservations_ask_update(const reservations_ask_run *run);
void reservations_ask_cancel(const reservations_ask_run *run);
void reservations_ask_reinstate(const reservations_ask_run *run);
void reservations_ask_book(const reservations_ask_run *run);

void reservations_ask_answer(const reservations_answered *answered, core_str_t text, ev_out *out);
void reservations_ask_refuse(const reservations_ask_run *run);
void reservations_ask_broken(const call_request *call, ev_out *out);
void reservations_ask_read(const reservations_ask_run *run, reservations_answered *answered);

extern const args_keys reservations_ask_get_keys;
extern const args_field reservations_ask_party_field;
extern const args_field reservations_ask_arrival_field;
extern const args_field reservations_ask_notes_field;
extern const args_field reservations_ask_table_optional;

void reservations_ask_reservation(const reservations_ask_run *run, uint8_t identity[RESERVATIONS_ID_BYTES]);
void reservations_ask_target_of(const reservations_ask_run *run, reservations_ask_target *target);
void reservations_ask_event_of(const reservations_ask_run *run, reservations_ask_target *target);
uint8_t reservations_ask_late_reason(const reservations_ask_values *values);
void reservations_ask_late_refusal(const reservations_ask_run *run, reservations_answered *answered, uint8_t reason);
void reservations_ask_table_into(char table[RESERVATIONS_TABLE_BYTES], core_str_t text);
uint64_t reservations_ask_matching(const reservations_ask_run *run, const reservations_ask_target *target,
                                   bool with_cancelled);

#endif
