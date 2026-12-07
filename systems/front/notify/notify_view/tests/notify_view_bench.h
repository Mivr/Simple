#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_TESTS_NOTIFY_VIEW_BENCH_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_TESTS_NOTIFY_VIEW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/view/rows/rows.h"
#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/notify/notify_view/notify_view.h"
#include "systems/front/shared/front_people/front_people.h"

enum {
    VB_ANA = 1,
    VB_BORIS = 2,
    VB_VERA = 3,
    VB_UNKNOWN = 9,
    VB_DIRECT_BYTES = 70000,
    VB_BULK_FIRST = 100000,
    VB_CONN = 0x11223344
};

typedef struct view_bench_reply {
    bool is_error;
    const char *text;
} view_bench_reply;

typedef struct view_bench_raise {
    uint16_t kind;
    uint8_t subject[NOTIFY_SUBJECT_BYTES];
    int32_t night;
    int64_t raised_utc;
    int64_t amount_cents;
    const char *title;
} view_bench_raise;

typedef struct view_bench_run {
    unsigned char bytes[VB_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t reads;
    bool refuse;
} view_bench_run;

bool view_bench_open(void);
void view_bench_adopt(const alerts_list *list, const front_people_people *people);
alerts_list *view_bench_list_mut(void);
const alerts_list *notify_view_bench_list(void);
front_people_people *view_bench_people_mut(void);
bool notify_view_bench_person(uint32_t number, const char *name);

int32_t view_bench_day(const char *date);
int64_t view_bench_local(const char *date, int32_t hour, int32_t minute);

view_bench_raise view_bench_numbered(uint16_t kind, uint32_t number, int64_t raised_utc, const char *title);
uint32_t view_bench_raise_one(const view_bench_raise *raise);
uint32_t view_bench_raise_many(size_t count, int64_t raised_utc);
bool view_bench_close(uint32_t notification, uint32_t person, int64_t done_utc, const char *note);
bool view_bench_close_incomplete(uint32_t notification, uint32_t person, int64_t done_utc, uint16_t note_bytes);
bool view_bench_close_reserving(uint32_t notification, uint16_t note_bytes);
void view_bench_note_room(uint32_t room);

notify_answered view_bench_listing(uint8_t show, int32_t from_day, int32_t to_day, uint16_t offset);
notify_answered view_bench_open_list(uint16_t offset);
notify_answered view_bench_marked(uint8_t outcome, uint32_t notification, uint8_t note_given);
notify_answered view_bench_refusal(uint8_t reason, uint32_t notification);

bool view_bench_run_is(const notify_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_run *run);
bool view_bench_run_text(const view_bench_run *run, core_str_t *text, bool *is_error);
bool notify_view_bench_shows(const notify_answered *answered, core_str_t *text, bool *is_error);
bool notify_view_bench_says(const notify_answered *answered, const char *tail, const view_bench_reply *reply);
const char *view_bench_ok(const notify_answered *answered);
const char *view_bench_error(const notify_answered *answered);
size_t view_bench_text_len(void);
const char *view_bench_line(const char *text, size_t line);
size_t view_bench_lines(const char *text);
const char *notify_view_bench_repeat(const char *unit, size_t times);

#endif
