#ifndef SYSTEMS_CLUB_D1_D1WIRE_SRC_D1WIRE_INTERNAL_H
#define SYSTEMS_CLUB_D1_D1WIRE_SRC_D1WIRE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jpull/jpull.h"
#include "lib/fmt/jw/jw.h"
#include "systems/club/d1/d1wire/d1wire.h"

enum {
    D1_ID_BYTES = 16,
    D1_SLUG_SUFFIX_BYTES = 6,
    D1_SLUG_BODY_MAX = CAL_TEXT - D1_SLUG_SUFFIX_BYTES,
    D1_UTC_TEXT_BYTES = 20,
    D1_CLOCK_TEXT_BYTES = 5,
    D1_UUID_ROOM = D1_UUID_TEXT_BYTES + 1,
    D1_ERROR_ROWS = 7,
    D1_TEXT_ROOM = RESV_NAME_MAX + RESV_PHONE_MAX + RESV_EMAIL_MAX + RESV_NOTES_MAX + RESV_CANCEL_REASON_MAX
};

typedef struct {
    core_str_t account;
    core_str_t database;
    core_str_t token;
    core_str_t manage_key;
    core_str_t brand[D1_BRANDS_MAX];
} d1_config_t;

typedef enum { D1_FAMILY_NONE, D1_FAMILY_EVENT, D1_FAMILY_SERIES, D1_FAMILY_RESV, D1_FAMILY_MISSING } d1_family_t;

enum {
    D1_COL_ID,
    D1_COL_EVENT,
    D1_COL_TBL,
    D1_COL_PARTY,
    D1_COL_ARRIVAL,
    D1_COL_STATUS,
    D1_COL_CANCELLED,
    D1_COL_CREATED,
    D1_COL_UPDATED,
    D1_COL_LANG,
    D1_COL_NAME,
    D1_COL_PHONE,
    D1_COL_EMAIL,
    D1_COL_NOTES,
    D1_COL_REASON,
    D1_COL_K,
    D1_COL_STARTS,
    D1_COL_ENDS,
    D1_COL_BRAND,
    D1_COL_SERIES,
    D1_COL_EXTRA,
    D1_COL_SOLD_OUT,
    D1_COL_KIND,
    D1_COLS,
    D1_COL_NONE = D1_COLS
};

typedef enum {
    D1_PLACE_ROOT,
    D1_PLACE_TOP,
    D1_PLACE_ERRORS,
    D1_PLACE_ERROR,
    D1_PLACE_RESULTS,
    D1_PLACE_RESULT,
    D1_PLACE_META,
    D1_PLACE_ROWS,
    D1_PLACE_ROW,
    D1_PLACE_AFTER
} d1_place_t;

typedef enum { D1_WALK_COMPLETE, D1_WALK_BROKEN, D1_WALK_STOPPED } d1_walk_rc_t;

typedef struct {
    uint32_t seen;
    uint32_t good;
    uint32_t bad;
    uint8_t ident[D1_ID_BYTES];
    uint8_t event[D1_ID_BYTES];
    uint8_t series[D1_ID_BYTES];
    int64_t starts_ms;
    int64_t ends_ms;
    int64_t created_ms;
    int64_t updated_ms;
    int64_t cancelled_ms;
    int64_t k_ms;
    uint16_t arrival_min;
    uint16_t text_len[RESV_TEXT_FIELDS];
    uint8_t party;
    uint8_t status;
    uint8_t kind;
    uint8_t flags;
    uint8_t brand;
    uint8_t extra;
    uint8_t name_len;
    uint8_t slug_len;
    bool cancelled_set;
    bool slug_fits;
    char lang[2];
    char table[RESV_TABLE_BYTES];
    char name[CAL_TEXT];
    char slug_body[D1_SLUG_BODY_MAX];
    char text[D1_TEXT_ROOM];
} d1_row_t;

typedef struct {
    bool present;
    bool valid;
    uint8_t status;
    uint8_t party;
    uint16_t arrival_min;
    char table[RESV_TABLE_BYTES];
    uint64_t notes_hash;
} d1_checked_row_t;

typedef struct {
    jpull_t parser;
    const d1wire_session_t *session;
    const club_commands_t *out;
    d1_family_t family;
    uint16_t operation;
    uint8_t kind;
    uint32_t columns;
    uint8_t arg[CLUB_NET_ARG_BYTES];
    d1_place_t place;
    size_t skip_depth;
    uint8_t member;
    bool shape_bad;
    bool stopped;
    bool success;
    bool error_taken;
    bool result_taken;
    bool result_seen;
    bool result_failed;
    bool code_ok;
    uint8_t error_row;
    int64_t error_code;
    int64_t changes;
    uint16_t rows;
    uint16_t skipped;
    uint16_t limit;
    uint8_t flags;
    bool has_prev;
    bool last_good;
    uint8_t prev[D1_ID_BYTES];
    uint8_t last_row[D1_ID_BYTES];
    uint8_t after_issued[D1_ID_BYTES];
    int64_t last_ms;
    d1_checked_row_t checked;
    uint16_t n_ids;
    bool ids_over;
    uint8_t ids[D1_MISSING_PAGE][D1_ID_BYTES];
    d1_row_t row;
    char scratch[D1_PARSE_SCRATCH_BYTES];
} d1_walk_t;

_Static_assert(sizeof(d1_walk_t) <= D1_PARSE_ARENA_BYTES, "the parse state fits the parse arena");

bool d1_config_read(const club_config_t *config, d1_config_t *out);
void d1_session_load(d1wire_session_t *session, const d1_config_t *config);
bool d1_uuid_lower(core_str_t text, uint8_t ident[D1_ID_BYTES]);
bool d1_all_zero(const uint8_t *bytes, size_t count);
bool d1_wanted_ok(const club_net_wanted_t *wanted);
bool d1_is_change_op(uint16_t operation);

size_t d1_utc_text(int64_t utc, char out[D1_UTC_TEXT_BYTES]);
bool d1_clock_text(uint16_t minutes, char out[D1_CLOCK_TEXT_BYTES]);
core_str_t d1_cut(core_str_t text, size_t max);
size_t d1_slug_body(core_str_t name, char body[D1_SLUG_BODY_MAX], bool *fits);
size_t d1_slug_join(const char *body, size_t len, bool fits, int32_t local_day, char out[CAL_TEXT]);

size_t d1_error_row(core_str_t message, uint8_t kind);
core_str_t d1_error_pattern(size_t row);

core_str_t d1_statement(uint16_t operation, uint8_t kind);

bool d1_body_write(const d1_config_t *config, const club_slices_t *slices, const club_net_wanted_t *wanted,
                   core_buf_t *scratch, size_t *body_at);
bool d1_outbound_for(const club_slices_t *slices, const d1_arg_change_t *arg, resv_outbound_t *outbound);
bool d1_push_params(json_writer_t *writer, const d1_config_t *config, const resv_outbound_t *outbound);
bool d1_missing_list(const club_slices_t *slices, const d1_arg_missing_t *arg, core_buf_t *scratch, core_str_t *list);
void d1_param_id(json_writer_t *writer, const uint8_t ident[D1_ID_BYTES]);
void d1_param_text(json_writer_t *writer, core_str_t text);

bool d1_command(const club_commands_t *out, uint16_t type, const void *payload, size_t count);
bool d1_issue(d1_walk_t *walk, uint16_t type, const void *payload, size_t count);
uint16_t d1_one_more(uint16_t count);

d1_walk_rc_t d1_walk(d1_walk_t *walk, core_str_t body);
void d1_row_begin(d1_walk_t *walk);
void d1_row_key(d1_walk_t *walk, core_str_t name);
void d1_row_value(d1_walk_t *walk, const jpull_tok_t *tok);
void d1_row_end(d1_walk_t *walk);
void d1_row_other(d1_walk_t *walk);
bool d1_column_ok(const d1_walk_t *walk, uint8_t column);
bool d1_brand_slot(const d1wire_session_t *session, const uint8_t ident[D1_ID_BYTES], uint8_t *slot);
core_str_t d1_row_text(const d1_row_t *row, size_t field);
char *d1_row_text_room(d1_row_t *row, size_t field);

void d1_event_end(d1_walk_t *walk);
void d1_series_end(d1_walk_t *walk);
void d1_resv_end(d1_walk_t *walk);
void d1_missing_end(d1_walk_t *walk);
bool d1_sweep_end(d1_walk_t *walk, uint16_t gap_type, uint8_t *verdict);

club_net_outcome_t d1_finish(d1_walk_t *walk, uint16_t http_status, uint8_t done_arg[CLUB_NET_DONE_ARG_BYTES]);

#endif
