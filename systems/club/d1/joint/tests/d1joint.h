#ifndef D1JOINT_H
#define D1JOINT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/d1/d1sync/d1sync.h"

enum {
    DJ_NOW = 1796817600,
    DJ_DAY_S = 86400,
    DJ_RESERVATIONS = 40,
    DJ_EVENTS = 30,
    DJ_SERIES = 5,
    DJ_ROWS_CAP = 64,
    DJ_EVENTS_CAP = 40,
    DJ_SERIES_CAP = 8,
    DJ_TEXT_BYTES = 1040,
    DJ_NAME_BYTES = 64,
    DJ_SMALL_BYTES = 24,
    DJ_EMAIL_BYTES = 160,
    DJ_UUID_ROOM = 37,
    DJ_TIME_ROOM = 32,
    DJ_CHAIN_MAX = 48,
    DJ_QUEUE_CAP = 4
};

enum { DJ_KIND_CLASS_BRAND = 0x2b, DJ_KIND_CLASS_EVENT = 0x3e, DJ_KIND_CLASS_SERIES = 0x5e, DJ_KIND_CLASS_ROW = 0x7e };

enum { DJ_ZONE_NONE = 0, DJ_ZONE_Z = 1, DJ_ZONE_OFFSET = 2 };

typedef enum { DJ_CONFIG_FULL = 0, DJ_CONFIG_NO_TOKEN = 1 } dj_config_t;

typedef enum { DJ_FAULT_NONE = 0, DJ_FAULT_LIMITED = 1, DJ_FAULT_LOST = 2 } dj_fault_t;

typedef enum {
    DJ_SQL_UNKNOWN = 0,
    DJ_SQL_CHANGED,
    DJ_SQL_ALL,
    DJ_SQL_MISSING,
    DJ_SQL_EVENTS,
    DJ_SQL_SERIES,
    DJ_SQL_CHECK,
    DJ_SQL_UPDATE,
    DJ_SQL_CANCEL,
    DJ_SQL_REINSTATE,
    DJ_SQL_BOOK,
    DJ_SQL_COUNT
} dj_sql_t;

typedef struct {
    uint8_t ident[16];
    uint8_t event[16];
    char table[DJ_SMALL_BYTES];
    int64_t party;
    char arrival[8];
    char lang[4];
    bool cancelled;
    bool created_precise;
    bool updated_precise;
    bool gone;
    int64_t created_ms;
    int64_t updated_ms;
    int64_t cancelled_ms;
    char text[RESV_TEXT_FIELDS][DJ_TEXT_BYTES];
    char normalized[DJ_EMAIL_BYTES];
    char token[DJ_SMALL_BYTES + 8];
} dj_row_t;

typedef struct {
    uint8_t ident[16];
    int64_t start_utc;
    int64_t end_utc;
    uint8_t brand;
    uint8_t extra;
    uint8_t status;
    uint8_t sold_out;
    int8_t series;
    bool gone;
    char name[DJ_NAME_BYTES];
} dj_event_t;

typedef struct {
    uint8_t ident[16];
    uint8_t kind;
    char name[DJ_NAME_BYTES];
} dj_series_t;

typedef struct {
    dj_row_t rows[DJ_ROWS_CAP];
    size_t n_rows;
    dj_event_t events[DJ_EVENTS_CAP];
    size_t n_events;
    dj_series_t series[DJ_SERIES_CAP];
    size_t n_series;
    int64_t now_utc;
    uint32_t served[DJ_SQL_COUNT];
    uint32_t exchanges;
    uint32_t writes;
    uint32_t errors;
    uint8_t fault;
    uint8_t fault_sql;
    uint32_t fault_times;
    uint16_t retry_after_s;
} dj_site_t;

typedef struct {
    uint32_t builds;
    uint32_t refused_builds;
    uint32_t commands;
    uint32_t failed_commands;
    uint32_t second_wanted;
    uint32_t d1_facts;
    uint32_t rejections;
    uint32_t failed_runs;
    uint32_t most_events;
    uint32_t storms;
    uint8_t last_outcome;
} dj_stats_t;

typedef struct {
    bool delivered;
    uint16_t status;
    uint16_t retry_after_s;
    size_t body_len;
} dj_answer_t;

extern dj_site_t dj_site;
extern dj_stats_t dj_stats;

bool dj_open(dj_config_t config);
size_t dj_tick(int64_t now_utc);
size_t dj_ticks(int64_t from_utc, int64_t to_utc, int64_t step_s);
void dj_sync_now(void);
hub_rc_t dj_command(uint16_t type, const void *payload, size_t bytes);
size_t dj_facts(void);
bool dj_quiet(void);
const d1sync_slice_t *dj_sync(void);
const resv_slice_t *dj_resv(void);
const resv_texts_t *dj_texts(void);
const cal_slice_t *dj_cal(void);

core_str_t dj_config_get(void *ctx, core_str_t key);
core_str_t dj_config_value(core_str_t key);
void dj_brand_id(uint8_t slot, uint8_t ident[16]);
bool dj_path_ok(core_str_t path);
bool dj_authorization_ok(core_str_t value);

void dj_id(uint8_t kind_class, uint8_t tag, uint8_t ident[16]);
size_t dj_id_text(const uint8_t ident[16], char text[DJ_UUID_ROOM]);
void dj_seed(void);
dj_row_t *dj_row_of(uint8_t tag);
dj_row_t *dj_row_by_id(const uint8_t ident[16]);
dj_event_t *dj_event_of(uint8_t tag);
size_t dj_live_rows(void);

size_t dj_time_text(int64_t millis, bool precise, uint8_t zone, char out[DJ_TIME_ROOM]);
size_t dj_key_text(int64_t millis, char out[DJ_TIME_ROOM]);
bool dj_parse_seconds(core_str_t text, int64_t *millis);
bool dj_parse_arrival(const char *text, uint16_t *minutes);

core_str_t dj_sql_text(dj_sql_t sql);
dj_sql_t dj_sql_of(core_str_t text);

dj_answer_t dj_serve(const club_request_t *request, char *body, size_t cap);
void dj_answer_open(json_writer_t *writer, core_buf_t *out);
bool dj_answer_close(json_writer_t *writer, int64_t changes);
void dj_answer_error(core_buf_t *out, int64_t code, const char *message);
void dj_write_row(json_writer_t *writer, const dj_row_t *row, bool with_key);
void dj_write_event(json_writer_t *writer, const dj_event_t *event);
void dj_write_series(json_writer_t *writer, const dj_series_t *series);

bool dj_param_text(const json_value_t *params, size_t index, core_str_t *out);
bool dj_param_int(const json_value_t *params, size_t index, int64_t *out);
bool dj_param_null(const json_value_t *params, size_t index);
bool dj_serve_pull(dj_sql_t sql, const json_value_t *params, json_writer_t *writer);
const char *dj_serve_write(dj_sql_t sql, const json_value_t *params, int64_t *changes);

uint32_t dj_request(const resv_request_t *request, const char *const texts[RESV_TEXT_FIELDS]);
uint32_t dj_request_update(uint8_t tag, uint8_t fields, uint8_t party, const char *table, const char *notes);
uint32_t dj_request_cancel(uint8_t tag, const char *reason);
uint32_t dj_request_reinstate(uint8_t tag);
uint32_t dj_request_book(uint8_t event_tag, const char *table, const char *const texts[RESV_TEXT_FIELDS]);
uint8_t dj_change_state(uint32_t change);
core_str_t dj_change_reason(uint32_t change);

size_t dj_row_mismatches(void);
size_t dj_calendar_mismatches(void);

#endif
