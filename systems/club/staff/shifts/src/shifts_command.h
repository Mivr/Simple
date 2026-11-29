#ifndef SHIFTS_SRC_COMMAND_H
#define SHIFTS_SRC_COMMAND_H

#include "systems/club/people/people/people.h"
#include "systems/club/staff/shifts/src/shifts_internal.h"

typedef struct {
    const shifts_slice_t *s;
    const cal_slice_t *cal;
    const people_slice_t *people;
    const ev_t *cmd;
    rx_emit_t *out;
} shifts_cmd_t;

typedef struct {
    uint8_t reason;
    uint8_t position;
    uint8_t slot;
    uint32_t person;
} shifts_problem_t;

void shifts_refuse(const shifts_cmd_t *c, const uint8_t id[CLUB_ID_BYTES], const shifts_problem_t *p);
void shifts_answer(const shifts_cmd_t *c, uint16_t type, const void *payload, size_t n);
bool shifts_offset_ok(int16_t offset);
bool shifts_pay_ok(int32_t pay_cents);

bool shifts_find_shift(const shifts_scope_t *sc, uint8_t position, uint8_t slot, shifts_item_t *out);
size_t shifts_count_shifts(const shifts_scope_t *sc);
bool shifts_other_holder(const shifts_scope_t *sc, uint32_t person, uint8_t position, uint8_t slot,
                         shifts_item_t *out);
unsigned shifts_top_slot(const shifts_scope_t *sc, uint8_t position);
bool shifts_takes_work(const shifts_scope_t *sc);
uint8_t shifts_room_problem(const shifts_cmd_t *c, const shifts_scope_t *sc);
shifts_row_t shifts_row_for(const shifts_scope_t *sc, const shifts_item_t *it);
void shifts_answer_row(const shifts_cmd_t *c, const uint8_t event[CLUB_ID_BYTES], const shifts_row_t *row);
shifts_problem_t shifts_key_problem(const shifts_cmd_t *c, const shifts_key_t *k, shifts_scope_t *sc,
                                    shifts_item_t *it);

void shifts_react_assign(const shifts_cmd_t *c);
void shifts_react_unassign(const shifts_cmd_t *c);
void shifts_react_add(const shifts_cmd_t *c);
void shifts_react_remove(const shifts_cmd_t *c);
void shifts_react_note(const shifts_cmd_t *c);
#endif
