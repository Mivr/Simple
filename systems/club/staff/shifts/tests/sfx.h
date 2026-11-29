#ifndef SHIFTS_TESTS_SFX_H
#define SHIFTS_TESTS_SFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/calendar/cal/cal.h"
#include "systems/club/people/people/people.h"
#include "systems/club/staff/shifts/shifts.h"

enum { SFX_FACTS_CAP = 8, SFX_LOG_CAP = 2048, SFX_HOUR = 3600, SFX_DAY = 86400 };

enum { SFX_BARMAN = 1, SFX_HOST = 2, SFX_DOOR = 3, SFX_DJ = 4 };

enum { SFX_SLICES = CLUB_SLICE_STAFF + 1 };

enum { SFX_ALEX = 1, SFX_SAM = 2, SFX_KIM = 3, SFX_JO = 4 };

static const int64_t SFX_T0 = 1830000000;

typedef struct {
    cal_slice_t cal;
    people_slice_t people;
    shifts_slice_t staff;
    ev_t facts[SFX_FACTS_CAP];
    unsigned n_facts;
    ev_t log[SFX_LOG_CAP];
    unsigned n_log;
} sfx_world_t;

void sfx_reset(sfx_world_t *w);
void sfx_event_id(uint8_t id[CLUB_ID_BYTES], unsigned n);
void sfx_series_id(uint8_t id[CLUB_ID_BYTES], unsigned n);
ev_t sfx_ev(uint16_t type, const void *payload, size_t n);

bool sfx_calendar_event(sfx_world_t *w, unsigned event, int64_t start_utc, int64_t end_utc);
bool sfx_calendar_series(sfx_world_t *w, unsigned series, const char *name);
bool sfx_calendar_link(sfx_world_t *w, unsigned event, unsigned series);
bool sfx_calendar_drop(sfx_world_t *w, unsigned event);
bool sfx_calendar_drop_series(sfx_world_t *w, unsigned series);
bool sfx_calendar_draft(sfx_world_t *w, unsigned event, const char *name);
uint32_t sfx_person(sfx_world_t *w, const char *name, const char *email);
bool sfx_person_removed(sfx_world_t *w, uint32_t person);

unsigned sfx_run(sfx_world_t *w, const ev_t *cmd);
unsigned sfx_send(sfx_world_t *w, uint16_t type, const void *payload, size_t n);
unsigned sfx_react_only(const sfx_world_t *w, uint16_t type, const void *payload, size_t n, ev_t *out);
unsigned sfx_tick(sfx_world_t *w, int64_t now_utc);
void sfx_fold(shifts_slice_t *s, uint16_t type, const void *payload, size_t n);
uint8_t sfx_reason(const sfx_world_t *w);
bool sfx_rejection(const sfx_world_t *w, shifts_rejected_t *out);
uint16_t sfx_fact_type(const sfx_world_t *w, unsigned i);

shifts_position_t sfx_position(uint8_t id, const char *name, int32_t pay_cents);
shifts_line_t sfx_line(uint8_t position, uint8_t count, int16_t start_offset, int16_t end_offset);
shifts_put_t sfx_put(unsigned event, uint8_t position, uint8_t slot, uint32_t person);
shifts_put_t sfx_put_times(unsigned event, uint8_t position, uint8_t slot, uint32_t person, int16_t start, int16_t end);
shifts_put_t sfx_put_pay(unsigned event, uint8_t position, uint8_t slot, uint32_t person, int32_t pay_cents);
shifts_key_t sfx_key(unsigned event, uint8_t position, uint8_t slot);
shifts_note_t sfx_note(unsigned event, uint8_t position, uint8_t slot, const char *text);
shifts_stage_t sfx_stage(unsigned series, uint8_t first, uint8_t total, const shifts_line_t *lines, uint8_t n);
shifts_commit_t sfx_commit(unsigned series, uint8_t total, int64_t since_utc);

bool sfx_positions(sfx_world_t *w);
unsigned sfx_defaults(sfx_world_t *w, unsigned series, const shifts_line_t *lines, uint8_t n, int64_t since_utc);
unsigned sfx_assign(sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot, uint32_t person);
unsigned sfx_add(sfx_world_t *w, unsigned event, uint8_t position, uint32_t person);
unsigned sfx_unassign(sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot);
unsigned sfx_remove(sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot);

bool sfx_event(const sfx_world_t *w, unsigned event, shifts_event_t *out);
size_t sfx_view(const sfx_world_t *w, unsigned event, shifts_shift_t *out, size_t cap);
uint32_t sfx_person_on(const sfx_world_t *w, unsigned event, uint8_t position, uint8_t slot);
const shifts_entry_t *sfx_entry(const shifts_slice_t *s, unsigned event);
void sfx_replay(const sfx_world_t *w, shifts_slice_t *out);
rx_wiring_t sfx_wiring(void);
int64_t sfx_start(unsigned event);
bool sfx_scene(sfx_world_t *w);
#endif
