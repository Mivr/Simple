#ifndef SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_TESTS_VIEW_SHIFTS_MODEL_H
#define SYSTEMS_VENUE_STAFF_VIEW_SHIFTS_TESTS_VIEW_SHIFTS_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/view_shifts/view_shifts.h"

enum { VM_TEXT_CAP = 70000, VM_BUDGET = 23744 };

typedef struct {
    const staff_answered_shifts *answered;
    const unsigned char *tail;
    uint32_t tail_bytes;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
    int64_t now;
} vm_input;

typedef struct {
    char text[VM_TEXT_CAP];
    size_t used;
    bool is_error;
    vm_input input;
    shifts_event events[VIEW_SHIFTS_EVENTS_CAP];
    shifts_person_shift mine[SHIFTS_EVENTS_CAP];
    shifts_shift view[SHIFTS_PER_EVENT];
} vm_model;

void vm_render(vm_model *model, const vm_input *input);
void vm_put(vm_model *model, const char *bytes, size_t length);
void vm_text(vm_model *model, const char *text);
void vm_number(vm_model *model, uint64_t value);
void vm_signed(vm_model *model, int64_t value);
void vm_who(vm_model *model, uint32_t person);
void vm_pos(vm_model *model, uint8_t position);
void vm_key(vm_model *model, uint8_t position, uint8_t slot);
void vm_money(vm_model *model, int32_t cents);
void vm_day(vm_model *model, int32_t day);
void vm_hm(vm_model *model, int64_t utc);
void vm_uuid(vm_model *model, const uint8_t identity[16]);
void vm_ename(vm_model *model, const shifts_event *event);
void vm_count(vm_model *model, uint64_t count, const char *one, const char *many);
bool vm_fits(const vm_model *model);
shifts_event vm_event(const vm_model *model, const uint8_t identity[16]);
size_t vm_view(vm_model *model, const shifts_event *event);
void vm_block(vm_model *model, const shifts_event *event);
void vm_person_line(vm_model *model, const shifts_person_shift *item);
void vm_minutes(vm_model *model, int32_t minutes);
void vm_defaults(vm_model *model, const shifts_series *defaults);
void vm_position_line(vm_model *model, const shifts_position *position);
void vm_warning(vm_model *model);
void vm_more(vm_model *model, size_t left, const char *what, size_t next);
void vm_reason(vm_model *model, uint8_t reason, uint8_t position, uint8_t slot, uint32_t person);
void vm_lists(vm_model *model);
void vm_person_list(vm_model *model, uint32_t person, bool mine, int32_t first_night, int32_t last_night, bool upcoming, bool one_night);
void vm_writes(vm_model *model);

#endif
