#ifndef SYSTEMS_OUTSIDE_D1_D1_PARSE_SRC_D1_PARSE_RULES_H
#define SYSTEMS_OUTSIDE_D1_D1_PARSE_SRC_D1_PARSE_RULES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/outside/d1/d1_parse/d1_parse.h"
#include "systems/venue/calendar/catalog/calendar_catalog.h"
#include "systems/venue/reservations/catalog/reservations_catalog.h"

enum {
    D1_PARSE_TOKEN_BYTES = 8192,
    D1_PARSE_DEPTH = 8,
    D1_PARSE_TEXT_FIELDS = 5,
    D1_PARSE_TEXT_ROOM = 1440,
    D1_PARSE_NAME_MAX = 56,
    D1_PARSE_SLUG_SUFFIX = 6,
    D1_PARSE_SLUG_BODY = D1_PARSE_NAME_MAX - D1_PARSE_SLUG_SUFFIX,
    D1_PARSE_ERROR_ROWS = 7,
    D1_PARSE_RESERVED = 0
};

enum { D1_PARSE_NONE, D1_PARSE_EVENT, D1_PARSE_SERIES, D1_PARSE_RESV, D1_PARSE_MISSING };

enum {
    D1_PARSE_COL_ID,
    D1_PARSE_COL_EVENT,
    D1_PARSE_COL_TBL,
    D1_PARSE_COL_PARTY,
    D1_PARSE_COL_ARRIVAL,
    D1_PARSE_COL_STATUS,
    D1_PARSE_COL_CANCELLED,
    D1_PARSE_COL_CREATED,
    D1_PARSE_COL_UPDATED,
    D1_PARSE_COL_LANG,
    D1_PARSE_COL_NAME,
    D1_PARSE_COL_PHONE,
    D1_PARSE_COL_EMAIL,
    D1_PARSE_COL_NOTES,
    D1_PARSE_COL_REASON,
    D1_PARSE_COL_KEY,
    D1_PARSE_COL_STARTS,
    D1_PARSE_COL_ENDS,
    D1_PARSE_COL_BRAND,
    D1_PARSE_COL_SERIES,
    D1_PARSE_COL_EXTRA,
    D1_PARSE_COL_SOLD_OUT,
    D1_PARSE_COL_KIND,
    D1_PARSE_COLS,
    D1_PARSE_COL_NONE = D1_PARSE_COLS
};

enum {
    D1_PARSE_AT_ROOT,
    D1_PARSE_AT_TOP,
    D1_PARSE_AT_ERRORS,
    D1_PARSE_AT_ERROR,
    D1_PARSE_AT_RESULTS,
    D1_PARSE_AT_RESULT,
    D1_PARSE_AT_META,
    D1_PARSE_AT_ROWS,
    D1_PARSE_AT_ROW,
    D1_PARSE_AT_AFTER
};

enum { D1_PARSE_COMPLETE, D1_PARSE_BROKEN, D1_PARSE_STOPPED, D1_PARSE_PAUSED };

enum { D1_PARSE_OUTCOME_PAUSED = 255 };

enum {
    D1_PARSE_PUT_EVENT,
    D1_PARSE_PUT_NAME,
    D1_PARSE_PUT_SLUG,
    D1_PARSE_PUT_BRAND,
    D1_PARSE_PUT_EVENT_SERIES,
    D1_PARSE_PUT_SERIES,
    D1_PARSE_PUT_EVENT_GAP,
    D1_PARSE_PUT_SERIES_GAP,
    D1_PARSE_PUT_RESV,
    D1_PARSE_PUT_CANCELLED,
    D1_PARSE_PUT_DROP,
    D1_PARSE_PUTS
};

typedef struct {
    uint32_t seen;
    uint32_t good;
    uint32_t bad;
    uint16_t arrival_min;
    uint16_t text_len[D1_PARSE_TEXT_FIELDS];
    uint8_t ident[D1_ID_BYTES];
    uint8_t event[D1_ID_BYTES];
    uint8_t series[D1_ID_BYTES];
    int64_t starts_ms;
    int64_t ends_ms;
    int64_t created_ms;
    int64_t updated_ms;
    int64_t cancelled_ms;
    int64_t key_ms;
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
    char lang[RESERVATIONS_LANG_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    char name[D1_PARSE_NAME_MAX];
    char slug_body[D1_PARSE_SLUG_BODY];
    char text[D1_PARSE_TEXT_ROOM];
} d1_parse_row;

typedef struct {
    bool present;
    bool valid;
    uint8_t status;
    uint8_t party;
    uint16_t arrival_min;
    char table[RESERVATIONS_TABLE_BYTES];
    uint64_t notes_hash;
} d1_parse_checked;

typedef struct {
    ev_out *out;
    const d1_parse_brands *brands;
    uint32_t first_row;
    uint32_t slice_end;
    uint32_t resume_offset;
    uint32_t pause_offset;
    uint32_t element;
    uint32_t issued;
    bool live;
    bool paused;
    bool misplaced;
    bool emit_failed;
} d1_parse_slice;

typedef struct {
    bool shape_bad;
    bool stopped;
    bool success;
    bool error_taken;
    bool result_taken;
    bool result_seen;
    bool result_failed;
    bool code_ok;
    uint8_t error_row;
    uint8_t place;
    uint8_t member;
    uint32_t skip_depth;
    int64_t error_code;
    int64_t changes;
} d1_parse_envelope;

typedef struct {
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
    uint16_t id_count;
    bool ids_over;
    uint8_t ids[D1_PARSE_MISSING_PAGE][D1_ID_BYTES];
} d1_parse_page;

typedef struct {
    jpull_t parser;
    d1_parse_slice slice;
    d1_parse_envelope envelope;
    d1_parse_page page;
    d1_parse_checked checked;
    uint16_t operation;
    uint8_t family;
    uint8_t kind;
    uint32_t columns;
    uint8_t arg[D1_ARG_BYTES];
    d1_parse_row row;
    unsigned char packed[D1_PARSE_TEXT_ROOM];
    char token[D1_PARSE_TOKEN_BYTES];
} d1_parse_walker;

typedef struct {
    uint64_t go_seq;
    uint32_t call;
    uint32_t retry_after_s;
    uint32_t first_row;
    uint32_t resume_offset;
    uint16_t operation;
    uint16_t http_status;
    uint8_t exchanged;
    bool inline_body;
    const uint8_t *arg;
    const uint8_t *hash;
    core_str_t body;
} d1_parse_job;

_Static_assert(sizeof(d1_parse_walker) <= D1_PARSE_SCRATCH_BYTES, "the walker fits the scratch");

void d1_parse_run(const d1_parse_job *job, const d1_parse_brands *brands, d1_parse_walker *walker, ev_out *out);
void d1_parse_give_up(const d1_parse_job *job, uint8_t outcome, ev_out *out);
bool d1_parse_arg_ok(uint16_t operation, const uint8_t *arg);
void d1_parse_walker_start(d1_parse_walker *walker, uint16_t operation, const uint8_t *arg);
int d1_parse_walk_run(d1_parse_walker *walker, core_str_t body);
void d1_parse_row_key(d1_parse_walker *walker, core_str_t name);
void d1_parse_row_value(d1_parse_walker *walker, const jpull_tok_t *tok);
bool d1_parse_column_ok(const d1_parse_walker *walker, uint8_t column);
bool d1_parse_brand_slot(const d1_parse_brands *brands, const uint8_t ident[D1_ID_BYTES], uint8_t *slot);
core_str_t d1_parse_row_text(const d1_parse_row *row, size_t field);
char *d1_parse_row_text_room(d1_parse_row *row, size_t field);
bool d1_parse_text_decode(d1_parse_walker *walker, const jpull_tok_t *tok, size_t field);
bool d1_parse_name_decode(d1_parse_walker *walker, const jpull_tok_t *tok);

void d1_parse_row_end(d1_parse_walker *walker);
void d1_parse_row_other(d1_parse_walker *walker);
void d1_parse_resv_end(d1_parse_walker *walker);
uint16_t d1_parse_one_more(uint16_t count);
bool d1_parse_issue(d1_parse_walker *walker, int put, const void *fixed, const void *tail, uint32_t tail_bytes);
bool d1_parse_put(ev_out *out, int put, const void *fixed, const void *tail, uint32_t tail_bytes);
bool d1_parse_put_brands(d1_parse_walker *walker);
bool d1_parse_sweep_end(d1_parse_walker *walker, int put, uint8_t *verdict);
bool d1_parse_drops(d1_parse_walker *walker);

uint8_t d1_parse_finish(d1_parse_walker *walker, uint16_t http_status, uint8_t done[D1_DONE_BYTES]);
uint8_t d1_parse_answer(d1_parse_walker *walker, uint16_t http_status, core_str_t body, uint8_t done[D1_DONE_BYTES]);

bool d1_parse_time_ms(core_str_t text, int64_t *millis);
bool d1_parse_key_ms(core_str_t text, int64_t *millis);
bool d1_parse_arrival(core_str_t text, uint16_t *minutes);
bool d1_parse_uuid(core_str_t text, uint8_t ident[D1_ID_BYTES]);
bool d1_parse_all_zero(const uint8_t *bytes, size_t count);
uint64_t d1_parse_notes_hash(core_str_t notes);
core_str_t d1_parse_cut(core_str_t text, size_t most);
size_t d1_parse_slug_body(core_str_t name, char body[D1_PARSE_SLUG_BODY], bool *fits);
size_t d1_parse_slug_join(const d1_parse_row *row, int32_t local_day, char out[D1_PARSE_NAME_MAX]);
size_t d1_parse_error_row(core_str_t message, uint8_t kind);
uint8_t d1_parse_error_verdict(size_t row, int64_t code, uint16_t http_status, char reason[D1_PARSE_REASON_BYTES]);

#endif
