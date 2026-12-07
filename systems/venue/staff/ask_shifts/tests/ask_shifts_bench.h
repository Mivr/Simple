#ifndef SYSTEMS_VENUE_STAFF_ASK_SHIFTS_TESTS_ASK_SHIFTS_BENCH_H
#define SYSTEMS_VENUE_STAFF_ASK_SHIFTS_TESTS_ASK_SHIFTS_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/venue/shared/venue_calendar/venue_calendar.h"
#include "systems/venue/shared/venue_people/venue_people.h"
#include "systems/venue/staff/ask_shifts/ask_shifts.h"
#include "systems/venue/staff/catalog/staff_catalog.h"
#include "systems/venue/staff/catalog/staff_tools.h"
#include "systems/venue/staff/shifts/shifts.h"

enum { BENCH_ALEX = 1, BENCH_SAM = 2, BENCH_KIM = 3, BENCH_JO = 4, BENCH_ROBIN = 5 };

enum { BENCH_BARMAN = 1, BENCH_HOST = 2, BENCH_SECURITY = 3, BENCH_DOOR = 4, BENCH_DJ = 5 };

enum { BENCH_TAIL_MAX = 8192, BENCH_PAYLOAD_MAX = 8192, BENCH_PERSON = 1 };

typedef enum { BENCH_VELVET = 0, BENCH_QUIET, BENCH_FRI, BENCH_LOUNGE, BENCH_SUN, BENCH_FRI2, BENCH_NAMES } bench_name;

typedef struct bench_event_spec {
    const char *uuid;
    const char *date;
    int32_t minute;
    int32_t minutes_long;
    const char *name;
    const char *series;
} bench_event_spec;

typedef struct bench_request {
    uint16_t kind;
    const void *fixed;
    uint32_t fixed_bytes;
    const void *tail;
    uint32_t tail_bytes;
} bench_request;

typedef struct bench_book {
    unsigned char bytes[BENCH_PAYLOAD_MAX];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t scratch_bytes;
    bool without_state;
} bench_book;

typedef struct bench_scene_state {
    const unsigned char *tail;
    uint32_t tail_bytes;
    uint32_t scratch_bytes;
    const shifts_roster *roster;
    const venue_calendar_calendar *calendar;
    const venue_people_people *people;
} bench_scene_state;

const char *bench_uuid_of(bench_name name);
bool bench_uuid(const char *text, uint8_t identity[STAFF_ID_BYTES]);
int64_t bench_local(const char *date, int32_t minute);

bool ask_shifts_bench_open(void);
evtest_kit *ask_shifts_bench_kit(void);
venue_calendar_calendar *bench_calendar_image(void);
venue_people_people *bench_people_image(void);
bool ask_shifts_bench_event(const bench_event_spec *spec);
bool bench_commit(void);
bool ask_shifts_bench_fold(uint16_t kind, const void *payload, uint32_t bytes);
bool ask_shifts_bench_position(uint8_t number, const char *name, int32_t pay_cents);
bool ask_shifts_bench_defaults(const char *series, const staff_default_line *lines, uint16_t count);
bool ask_shifts_bench_row(const char *event, const staff_shift_row *row);
bool ask_shifts_bench_note(const char *event, uint8_t position, uint8_t slot, const char *text);
bool ask_shifts_bench_scene(void);

call_request ask_shifts_bench_call(uint16_t tool, uint32_t args_bytes);
evtest_rc ask_shifts_bench_send(const call_request *call, const void *tail, uint32_t tail_bytes, bool stored);
evtest_rc ask_shifts_bench_ask(uint16_t tool, const char *arguments);
bool ask_shifts_bench_answered(uint16_t tool, const char *arguments, const staff_answered_shifts *answered, const char *text);
bool bench_refused(uint16_t tool, const char *arguments, const char *text);
bool ask_shifts_bench_broken(uint16_t tool, const char *arguments);
bool ask_shifts_bench_read(uint16_t tool, const char *arguments, const staff_answered_shifts *answered);
bool ask_shifts_bench_requested(uint16_t tool, const char *arguments, const bench_request *request);
bool ask_shifts_bench_silent(uint16_t tool, const char *arguments);
uint32_t ask_shifts_bench_outputs(void);
bool ask_shifts_bench_output(uint32_t index, uint16_t *kind, const unsigned char **payload, uint32_t *bytes);
void bench_direct(const bench_scene_state *scene, const call_request *call, bench_book *book);

staff_put_shift ask_shifts_bench_put(uint16_t tool, const char *event, uint8_t position, uint8_t slot);
staff_shift_key ask_shifts_bench_key(uint16_t tool, const char *event, uint8_t position, uint8_t slot);
bool bench_put_is(uint16_t tool, const char *arguments, const staff_put_shift *put, const char *note);
bool bench_key_is(uint16_t tool, const char *arguments, const staff_shift_key *key);

#endif
