#ifndef SYSTEMS_VENUE_FEEDBACK_FEEDBACK_VIEW_TESTS_FEEDBACK_VIEW_BENCH_H
#define SYSTEMS_VENUE_FEEDBACK_FEEDBACK_VIEW_TESTS_FEEDBACK_VIEW_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/feedback/feedback_view/feedback_view.h"
#include "systems/venue/feedback/requests/requests.h"
#include "systems/venue/shared/venue_people/venue_people.h"

enum {
    VB_NOW = 1795946400,
    VB_MINUTE = 60,
    VB_HOUR = 3600,
    VB_DAY = 86400,
    VB_WEEK = 604800,
    VB_MIRA = 1,
    VB_TEO = 2,
    VB_DARA = 3,
    VB_TEXT_MAX = 8192,
    VB_DIRECT_BYTES = 70000
};

typedef struct view_bench_reply {
    bool is_error;
    const char *text;
} view_bench_reply;

typedef struct view_bench_new {
    uint32_t author;
    uint8_t kind;
    uint8_t missing;
    int64_t when;
    const char *title;
    const char *body;
} view_bench_new;

typedef struct view_bench_move {
    uint32_t person;
    uint32_t request;
    uint32_t duplicate_of;
    uint8_t status;
    int64_t when;
    const char *note;
} view_bench_move;

typedef struct view_bench_edit {
    uint32_t person;
    uint32_t request;
    uint8_t edits;
    uint8_t missing;
    int64_t when;
    const char *title;
    const char *body;
} view_bench_edit;

typedef struct view_bench_direct_run {
    unsigned char bytes[VB_DIRECT_BYTES];
    uint32_t reserved_bytes;
    uint16_t reserved_kind;
    uint32_t reserves;
    uint32_t commits;
    uint32_t reads;
} view_bench_direct_run;

bool feedback_view_bench_open(void);
evtest_kit *view_bench_kit(void);
bool view_bench_standard(void);
void view_bench_now(int64_t seconds);
void view_bench_time_unknown(void);
bool feedback_view_bench_person(uint32_t number, const char *name);
void feedback_view_bench_stored_people_count(uint32_t count);
void view_bench_name_byte(uint32_t number, unsigned value);
requests_book *view_bench_book_mut(void);
const requests_book *feedback_view_bench_book(void);
const venue_people_people *feedback_view_bench_people(void);

uint32_t feedback_view_bench_request(const view_bench_new *request);
uint32_t view_bench_feature(uint32_t author, int64_t when, const char *title);
uint32_t view_bench_bug(uint32_t author, int64_t when, const char *title);
bool view_bench_comment(uint32_t author, uint32_t request, int64_t when, const char *text);
bool view_bench_partial_comment(uint32_t author, uint32_t request, int64_t when, const char *text);
bool view_bench_move_to(const view_bench_move *change);
bool view_bench_edit_to(const view_bench_edit *change);
bool view_bench_standard_pair(void);

feedback_answered feedback_view_bench_answered(uint16_t tool, uint8_t outcome, uint32_t request);
feedback_answered feedback_view_bench_refused(uint16_t tool, uint8_t reason, uint32_t request);
feedback_answered view_bench_list(uint8_t word, uint8_t kind, uint32_t position);
feedback_answered view_bench_get(uint32_t request, uint32_t position);
evtest_rc feedback_view_bench_deliver(const feedback_answered *answered, const char *tail, bool stored);
bool feedback_view_bench_rendered(core_str_t *text, bool *is_error);
bool feedback_view_bench_reply_is(const feedback_answered *answered, const char *tail, const view_bench_reply *reply);
bool view_bench_says(const feedback_answered *answered, const char *text);
bool view_bench_fails(const feedback_answered *answered, const char *text);
const char *feedback_view_bench_text(void);
bool feedback_view_bench_has(const char *part);
bool feedback_view_bench_starts(const char *part);
bool feedback_view_bench_shows(const feedback_answered *answered, bool *is_error);
bool view_bench_show(const feedback_answered *answered);

const char *view_bench_repeat(const char *unit, size_t times);
const char *view_bench_join(const char *first, const char *second);
const char *view_bench_id(uint32_t request);

bool view_bench_direct_is(const feedback_answered *answered, const char *tail, uint32_t tail_bytes, view_bench_direct_run *run);
bool view_bench_direct_text(const view_bench_direct_run *run, core_str_t *text, bool *is_error);
bool feedback_view_bench_direct_reply(const view_bench_direct_run *run, const view_bench_reply *reply);
bool view_bench_direct_says(const feedback_answered *answered, const char *text, bool is_error);

#endif
