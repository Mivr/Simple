#ifndef SHIFTTOOL_SRC_IMPL_H
#define SHIFTTOOL_SRC_IMPL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/people/people/people.h"
#include "systems/club/staff/shifttool/shifttool.h"

enum {
    SHIFTTOOL_TEXT_BUDGET = 24000,
    SHIFTTOOL_TRAILER_RESERVE = 256,
    SHIFTTOOL_ARG_SHOWN = 64,
    SHIFTTOOL_UUID_CAP = 37,
    SHIFTTOOL_RANGE_NIGHTS = 31,
    SHIFTTOOL_DEFAULT_NIGHTS = 7,
    SHIFTTOOL_CANCELLED = 3,
    SHIFTTOOL_DAY_S = 86400,
    SHIFTTOOL_FOLLOW_DAYS = 366,
    SHIFTTOOL_SLOT_MAX = 255,
    SHIFTTOOL_COUNT_MAX = 12
};

typedef enum { SHIFTTOOL_CHANGED, SHIFTTOOL_UNCHANGED, SHIFTTOOL_REFUSED, SHIFTTOOL_NOT_RECORDED } shifttool_outcome_t;

typedef struct {
    shifttool_ctx_t *ctx;
    const shifts_slice_t *staff;
    const cal_slice_t *cal;
    const people_slice_t *people;
    int64_t now;
    uint32_t caller;
    const json_value_t *args;
    core_buf_t *text;
    bool *is_error;
    size_t n_facts;
    size_t n_first;
    size_t n_second;
    bool second_started;
} shifttool_call_t;

typedef struct {
    bool upcoming;
    bool one_night;
    int32_t from;
    int32_t to;
    const char *word;
    size_t offset;
} shifttool_span_t;

typedef struct {
    const char *const *names;
    size_t n;
} shifttool_names_t;

typedef struct {
    bool start_given;
    bool end_given;
    int32_t start_min;
    int32_t end_min;
    bool pay_given;
    int32_t pay_cents;
    bool note_given;
    core_str_t note;
} shifttool_extras_t;

typedef bool (*shifttool_item_fn)(shifttool_call_t *c, size_t index);

void shifttool_put(core_buf_t *text, const char *literal);
void shifttool_put_u64(core_buf_t *text, uint64_t value);
void shifttool_put_i64(core_buf_t *text, int64_t value);
void shifttool_put_count(core_buf_t *text, size_t n, const char *one, const char *many);
void shifttool_put_money(core_buf_t *text, int32_t cents);
void shifttool_put_day(core_buf_t *text, int32_t day);
void shifttool_put_dow(core_buf_t *text, int32_t day);
void shifttool_put_hm(core_buf_t *text, int64_t utc);
void shifttool_put_minutes(core_buf_t *text, int32_t minutes);
void shifttool_put_uuid(core_buf_t *text, const uint8_t id[CLUB_ID_BYTES]);
void shifttool_put_shown(core_buf_t *text, core_str_t value);
void shifttool_put_field(core_buf_t *text, const char *field, size_t cap);

void shifttool_put_who(const shifttool_call_t *c, uint32_t person);
void shifttool_put_pos(const shifttool_call_t *c, uint8_t position);
void shifttool_put_key(const shifttool_call_t *c, uint8_t position, uint8_t slot);
void shifttool_put_ename(const shifttool_call_t *c, const shifts_event_t *ev);
void shifttool_put_sname(const shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]);
void shifttool_put_series(const shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]);
void shifttool_put_night(const shifttool_call_t *c, const shifts_event_t *ev);

void shifttool_put_header(const shifttool_call_t *c, const shifts_event_t *ev);
void shifttool_put_shift(const shifttool_call_t *c, const shifts_event_t *ev, const shifts_shift_t *x);
size_t shifttool_view(shifttool_call_t *c, const shifts_event_t *ev);
void shifttool_put_block(shifttool_call_t *c, const shifts_event_t *ev);
void shifttool_put_person_line(const shifttool_call_t *c, const shifts_person_shift_t *x);
void shifttool_put_defaults(const shifttool_call_t *c, const shifts_series_t *d);
void shifttool_put_position(const shifttool_call_t *c, const shifts_position_t *p);
void shifttool_put_warning(const shifttool_call_t *c);
void shifttool_line(const shifttool_call_t *c, const char *line);

bool shifttool_begin(void *ctx, const json_value_t *args, const shifttool_names_t *names, core_buf_t *text,
                     bool *is_error, shifttool_call_t *c);
bool shifttool_done(const shifttool_call_t *c);
bool shifttool_fail(const shifttool_call_t *c, const char *message);
bool shifttool_fail_arg(const shifttool_call_t *c, const char *before, core_str_t value, const char *after);
const json_value_t *shifttool_arg(const shifttool_call_t *c, const char *name);
bool shifttool_given(const shifttool_call_t *c, const char *name);

bool shifttool_read_date(const shifttool_call_t *c, const char *name, int32_t *night);
bool shifttool_read_offset(const shifttool_call_t *c, size_t *offset);
bool shifttool_read_event_id(const shifttool_call_t *c, shifts_event_t *ev);
bool shifttool_event_on_night(shifttool_call_t *c, int32_t night, shifts_event_t *ev);
bool shifttool_read_event(shifttool_call_t *c, shifts_event_t *ev);
bool shifttool_read_position(const shifttool_call_t *c, bool required, uint8_t *position);
bool shifttool_read_slot(const shifttool_call_t *c, uint8_t *slot);
bool shifttool_read_person(const shifttool_call_t *c, bool required, uint32_t *person);
bool shifttool_read_pay(const shifttool_call_t *c, const char *name, bool *given, int32_t *cents);
bool shifttool_read_extras(const shifttool_call_t *c, shifttool_extras_t *x);
bool shifttool_read_series(const shifttool_call_t *c, uint8_t series[CLUB_ID_BYTES]);
bool shifttool_text_ok(core_str_t text);
bool shifttool_offsets(const shifttool_call_t *c, const shifts_event_t *ev, const shifttool_extras_t *x,
                       const shifts_shift_t *current, shifts_put_t *put);

shifttool_outcome_t shifttool_submit(shifttool_call_t *c, uint16_t type, const void *payload, size_t bytes);
bool shifttool_fact(const shifttool_call_t *c, uint16_t type, void *out, size_t bytes);
void shifttool_put_refusal(const shifttool_call_t *c, const char *prefix);
bool shifttool_answer_failure(shifttool_call_t *c, shifttool_outcome_t outcome);
bool shifttool_refuse_twice(const shifttool_call_t *call, uint32_t person, uint8_t position, uint8_t slot);
bool shifttool_note_room(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot,
                         const shifttool_extras_t *x);
void shifttool_note(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot,
                    const shifttool_extras_t *x);
void shifttool_overlaps(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, uint8_t slot);

const shifts_shift_t *shifttool_find_shift(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position,
                                           uint8_t slot);
bool shifttool_refresh(shifttool_call_t *c, shifts_event_t *ev);
uint8_t shifttool_open_slot(shifttool_call_t *c, const shifts_event_t *ev, uint8_t position, bool highest);
bool shifttool_no_open(const shifttool_call_t *c, uint8_t position);
void shifttool_finish_event(shifttool_call_t *c, shifts_event_t *ev, uint8_t position, uint8_t slot);
size_t shifttool_items(shifttool_call_t *c, size_t offset, size_t n, shifttool_item_fn fn);
void shifttool_more(const shifttool_call_t *c, size_t left, const char *what, size_t next_offset);
bool shifttool_fits(const shifttool_call_t *c);

bool shifttool_list_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_my_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
void shifttool_list_person(shifttool_call_t *c, uint32_t person, const shifttool_span_t *span);
bool shifttool_assign_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_unassign_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_add_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_remove_shift(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_list_default_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_set_default_shifts(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_read_selector(shifttool_call_t *c, uint8_t series[CLUB_ID_BYTES], bool *chosen);
void shifttool_put_followers(shifttool_call_t *c, const uint8_t series[CLUB_ID_BYTES]);
bool shifttool_read_lines(const shifttool_call_t *c, shifts_line_t *lines, uint8_t *n);
bool shifttool_list_positions(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
bool shifttool_set_position(void *ctx, const json_value_t *args, core_buf_t *text, bool *is_error);
#endif
