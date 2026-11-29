#ifndef SYSTEMS_CLUB_D1_D1WIRE_TESTS_D1FX_H
#define SYSTEMS_CLUB_D1_D1WIRE_TESTS_D1FX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/d1/d1wire/d1wire.h"

enum {
    D1FX_ACCOUNT,
    D1FX_DATABASE,
    D1FX_TOKEN,
    D1FX_MANAGE_KEY,
    D1FX_BRAND_1,
    D1FX_KEYS = D1FX_BRAND_1 + D1_BRANDS_MAX
};

enum {
    D1FX_COMMANDS_CAP = 4096,
    D1FX_DOC_ROOM = 262144,
    D1FX_SCRATCH_ROOM = 16384,
    D1FX_NOW = 1795953600,
    D1FX_EVENT_START = 1796500800,
    D1FX_EVENT_END = 1796522400,
    D1FX_PERSON = 7,
    D1FX_NO_FAILURE = -1
};

enum {
    D1FX_COL_ID,
    D1FX_COL_EVENT,
    D1FX_COL_TBL,
    D1FX_COL_PARTY,
    D1FX_COL_ARRIVAL,
    D1FX_COL_STATUS,
    D1FX_COL_CANCELLED,
    D1FX_COL_CREATED,
    D1FX_COL_UPDATED,
    D1FX_COL_LANG,
    D1FX_COL_NAME,
    D1FX_COL_PHONE,
    D1FX_COL_EMAIL,
    D1FX_COL_NOTES,
    D1FX_COL_REASON,
    D1FX_COL_K,
    D1FX_COL_STARTS,
    D1FX_COL_ENDS,
    D1FX_COL_BRAND,
    D1FX_COL_SERIES,
    D1FX_COL_EXTRA,
    D1FX_COL_SOLD_OUT,
    D1FX_COL_KIND,
    D1FX_COLS
};

typedef struct {
    const char *value[D1FX_COLS];
    const char *tail;
} d1fx_row_t;

typedef struct {
    const char *value[D1FX_KEYS];
    core_str_t asked[64];
    size_t n_asked;
} d1fx_config_t;

extern const char d1fx_account[];
extern const char d1fx_database[];
extern const char d1fx_token[];
extern const char d1fx_manage_key[];
extern const char d1fx_brand_1[];
extern const char d1fx_brand_2[];
extern const char d1fx_brand_1_id[];
extern const char d1fx_brand_2_id[];
extern const char d1fx_event_a[];
extern const char d1fx_event_b[];
extern const char d1fx_resv_a[];
extern const char d1fx_resv_b[];

extern const char d1fx_sql_resv_changed[];
extern const char d1fx_sql_resv_all[];
extern const char d1fx_sql_missing[];
extern const char d1fx_sql_check[];
extern const char d1fx_sql_series[];
extern const char d1fx_sql_events[];
extern const char d1fx_sql_update[];
extern const char d1fx_sql_cancel[];
extern const char d1fx_sql_reinstate[];
extern const char d1fx_sql_book[];

void d1fx_reset(void);
d1fx_config_t *d1fx_config_values(void);
club_config_t d1fx_config(void);
club_slices_t d1fx_slices(void);
void d1fx_hide_slice(uint8_t slice);
club_commands_t d1fx_commands(void);
d1wire_session_t *d1fx_session(void);
cal_slice_t *d1fx_cal(void);
resv_slice_t *d1fx_resv(void);
resv_texts_t *d1fx_texts(void);

void d1fx_id(const char *uuid, uint8_t ident[16]);
core_str_t d1fx_str(const char *text);
const ev_type_t *d1fx_row_of(uint16_t type);
ev_t d1fx_event(uint16_t type, const void *payload, size_t count);

size_t d1fx_n_commands(void);
const ev_t *d1fx_command_at(size_t pos);
void d1fx_forget_commands(void);
void d1fx_fail_at(long pos);
size_t d1fx_rejections(void);
bool d1fx_command_is(size_t pos, uint16_t type, const void *payload, size_t count);
size_t d1fx_count_type(uint16_t type);
const char *d1fx_numbered_id(const char *prefix, size_t number);
bool d1fx_run(uint16_t type, const void *payload, size_t count);

bool d1fx_build(const club_net_wanted_t *wanted, club_request_t *request);
bool d1fx_build_in(const club_net_wanted_t *wanted, size_t scratch_cap, club_request_t *request);
bool d1fx_prepare(void);
uint32_t d1fx_request(const resv_request_t *request, const char *const texts[RESV_TEXT_FIELDS]);
bool d1fx_put_resv(const char *uuid, const char *event, uint8_t status);

club_net_wanted_t d1fx_wanted(uint16_t operation, const void *arg, size_t count);
club_net_outcome_t d1fx_parse(const club_net_wanted_t *wanted, uint16_t status, core_str_t body,
                              uint8_t done[CLUB_NET_DONE_ARG_BYTES]);
club_net_outcome_t d1fx_parse_in(const club_net_wanted_t *wanted, uint16_t status, core_str_t body,
                                 size_t arena_cap, uint8_t done[CLUB_NET_DONE_ARG_BYTES]);

void d1fx_doc_start(void);
void d1fx_put(const char *text);
void d1fx_put_row(const d1fx_row_t *row);
void d1fx_open_rows(void);
void d1fx_close_rows(const char *result_tail, const char *top_tail);
core_str_t d1fx_doc(void);
core_str_t d1fx_answer(const d1fx_row_t *rows, size_t count);
d1fx_row_t d1fx_resv_row(const char *id_json);
d1fx_row_t d1fx_changed_row(const char *id_json, const char *k_json);
d1fx_row_t d1fx_event_row(const char *id_json);
d1fx_row_t d1fx_series_row(const char *id_json, const char *name_json);
const char *d1fx_quoted(const char *text);
bool d1fx_contains(const void *bytes, size_t count, const char *needle);
const char *d1fx_repeat(const char *unit, size_t times);

#endif
