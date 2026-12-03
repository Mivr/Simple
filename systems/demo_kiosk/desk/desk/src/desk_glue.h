#ifndef SYSTEMS_DEMO_KIOSK_DESK_DESK_SRC_DESK_GLUE_H
#define SYSTEMS_DEMO_KIOSK_DESK_DESK_SRC_DESK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/demo_kiosk/desk/catalog/desk_catalog.h"
#include "systems/demo_kiosk/desk/desk/desk.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum {
    DESK_SLOT_COUNTS_ADD = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    DESK_SLOT_COUNTS_ADDED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1,
    DESK_SLOT_COUNTS_REFUSED = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 2
};

const desk_book *desk_read_book(const ev_view *view);
unsigned char *desk_emit_counts_add(ev_out *out, const counts_add *event, uint32_t tail_bytes);
bool desk_emit_waiting(ev_out *out, const desk_waiting *event);
bool desk_emit_answer(ev_out *out, const desk_answer *event);

void desk_on_ask(const ev_view *view, const ev_head *head, const desk_ask *event, ev_out *out);
void desk_on_added(const ev_view *view, const ev_head *head, const counts_added *event, ev_out *out);
void desk_on_refused(const ev_view *view, const ev_head *head, const counts_refused *event, ev_out *out);
void desk_on_step_refused(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void desk_book_on_waiting(desk_book *state, const ev_head *head, const desk_waiting *event);
void desk_book_on_counts_add(desk_book *state, const ev_head *head, const counts_add *event, ev_bytes tail);
void desk_book_on_answer(desk_book *state, const ev_head *head, const desk_answer *event);
void desk_roster_on_present(desk_roster *state, const ev_head *head, const roll_present *event, ev_bytes tail);

#endif
