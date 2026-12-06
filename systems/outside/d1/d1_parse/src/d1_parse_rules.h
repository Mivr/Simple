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
    D1_PARSE_TOKEN_BYTES = 8192, D1_PARSE_DEPTH = 8, D1_PARSE_TEXT_FIELDS = 5, D1_PARSE_TEXT_ROOM = 1440,
    D1_PARSE_NAME_MAX = 56, D1_PARSE_SLUG_SUFFIX = 6, D1_PARSE_SLUG_BODY = D1_PARSE_NAME_MAX - D1_PARSE_SLUG_SUFFIX,
    D1_PARSE_ERROR_ROWS = 7
};

enum { D1_PARSE_NONE, D1_PARSE_EVENT, D1_PARSE_SERIES, D1_PARSE_RESV, D1_PARSE_MISSING };

enum {
    D1_PARSE_COL_ID, D1_PARSE_COL_EVENT, D1_PARSE_COL_TBL, D1_PARSE_COL_PARTY, D1_PARSE_COL_ARRIVAL, D1_PARSE_COL_STATUS,
    D1_PARSE_COL_CANCELLED, D1_PARSE_COL_CREATED, D1_PARSE_COL_UPDATED, D1_PARSE_COL_LANG, D1_PARSE_COL_NAME,
    D1_PARSE_COL_PHONE, D1_PARSE_COL_EMAIL, D1_PARSE_COL_NOTES, D1_PARSE_COL_REASON, D1_PARSE_COL_KEY,
    D1_PARSE_COL_STARTS, D1_PARSE_COL_ENDS, D1_PARSE_COL_BRAND, D1_PARSE_COL_SERIES, D1_PARSE_COL_EXTRA,
    D1_PARSE_COL_SOLD_OUT, D1_PARSE_COL_KIND, D1_PARSE_COLS, D1_PARSE_COL_NONE = D1_PARSE_COLS
};

enum {
    D1_PARSE_AT_ROOT, D1_PARSE_AT_TOP, D1_PARSE_AT_ERRORS, D1_PARSE_AT_ERROR, D1_PARSE_AT_RESULTS, D1_PARSE_AT_RESULT,
    D1_PARSE_AT_META, D1_PARSE_AT_ROWS, D1_PARSE_AT_ROW, D1_PARSE_AT_AFTER
};

enum { D1_PARSE_COMPLETE, D1_PARSE_BROKEN, D1_PARSE_STOPPED, D1_PARSE_PAUSED };

enum { D1_PARSE_OUTCOME_PAUSED = 255 };

enum {
    D1_PARSE_PUT_EVENT, D1_PARSE_PUT_NAME, D1_PARSE_PUT_SLUG, D1_PARSE_PUT_BRAND, D1_PARSE_PUT_EVENT_SERIES,
    D1_PARSE_PUT_SERIES, D1_PARSE_PUT_EVENT_GAP, D1_PARSE_PUT_SERIES_GAP, D1_PARSE_PUT_RESV, D1_PARSE_PUT_CANCELLED,
    D1_PARSE_PUT_DROP, D1_PARSE_PUTS
};

typedef struct d1_parse_row {
    uint32_t seen, good, bad;
    uint16_t arrival_min;
    uint16_t text_len[D1_PARSE_TEXT_FIELDS];
    uint8_t ident[D1_ID_BYTES], event[D1_ID_BYTES], series[D1_ID_BYTES];
    int64_t starts_ms, ends_ms, created_ms, updated_ms, cancelled_ms, key_ms;
    uint8_t party, status, kind, flags, brand, extra, name_len, slug_len;
    bool cancelled_set, slug_fits;
    char lang[RESERVATIONS_LANG_BYTES];
    char table[RESERVATIONS_TABLE_BYTES];
    char name[D1_PARSE_NAME_MAX];
    char slug_body[D1_PARSE_SLUG_BODY];
    char text[D1_PARSE_TEXT_ROOM];
} d1_parse_row;

typedef struct d1_parse_checked {
    bool present, valid;
    uint8_t status, party;
    uint16_t arrival_min;
    char table[RESERVATIONS_TABLE_BYTES];
    uint64_t notes_hash;
} d1_parse_checked;

typedef struct d1_parse_span {
    ev_out *out;
    const d1_parse_brands *brands;
    uint32_t first_row, slice_end, resume_offset, pause_offset, element, issued;
    bool live, paused, misplaced, emit_failed;
} d1_parse_span;

typedef struct d1_parse_envelope {
    bool shape_bad, stopped, success, error_taken, result_taken, result_seen, result_failed, code_ok;
    uint8_t error_row, place, member;
    uint32_t skip_depth;
    int64_t error_code, changes;
} d1_parse_envelope;

typedef struct d1_parse_page {
    uint16_t rows, skipped, limit;
    uint8_t flags;
    bool has_prev, last_good;
    uint8_t prev[D1_ID_BYTES], last_row[D1_ID_BYTES], after_issued[D1_ID_BYTES];
    int64_t last_ms;
    uint16_t id_count;
    bool ids_over;
    uint8_t ids[D1_PARSE_MISSING_PAGE][D1_ID_BYTES];
} d1_parse_page;

typedef struct d1_parse_walker {
    jpull_t parser;
    d1_parse_span slice;
    d1_parse_envelope envelope;
    d1_parse_page page;
    d1_parse_checked checked;
    uint16_t operation;
    uint8_t family, kind;
    uint32_t columns;
    uint8_t arg[D1_ARG_BYTES];
    d1_parse_row row;
    unsigned char packed[D1_PARSE_TEXT_ROOM];
    char token[D1_PARSE_TOKEN_BYTES];
} d1_parse_walker;

typedef struct d1_parse_job {
    uint64_t go_seq;
    uint32_t call, retry_after_s, first_row, resume_offset;
    uint16_t operation, http_status;
    uint8_t exchanged;
    bool inline_body;
    const uint8_t *arg, *hash;
    core_str_t body;
} d1_parse_job;

_Static_assert(sizeof(d1_parse_walker) <= D1_PARSE_SCRATCH_BYTES, "the walker fits the scratch");

void d1_parse_run(const d1_parse_job *job, const d1_parse_brands *brands, d1_parse_walker *walker, ev_out *out);
void d1_parse_give_up(const d1_parse_job *job, uint8_t outcome, ev_out *out);
const d1_parse_book *d1_parse_call_of(const d1_parse_walk *walk, uint64_t go_seq);
bool d1_parse_claims(const d1_parse_walk *walk, uint64_t go_seq);
bool d1_parse_slice_open(const d1_parse_walk *walk, const d1_parse_slice *event);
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
bool d1_parse_issue(d1_parse_walker *walker, int put, const void *fixed, core_str_t tail);
bool d1_parse_put(ev_out *out, int put, const void *fixed, core_str_t tail);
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
