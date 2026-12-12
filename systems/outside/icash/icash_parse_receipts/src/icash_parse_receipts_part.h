#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_SRC_ICASH_PARSE_RECEIPTS_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_RECEIPTS_SRC_ICASH_PARSE_RECEIPTS_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/outside/icash/icash_parse_receipts/src/icash_parse_receipts_glue.h"

enum { RECEIPTS_KIND_PUT_RECEIPT = 0, RECEIPTS_KIND_TAKEN_UP_TO = 1, RECEIPTS_KIND_LISTED = 2, RECEIPTS_KINDS = 3 };

enum { RECEIPTS_STATUS_MISSING = 0, RECEIPTS_STATUS_ZERO = 1, RECEIPTS_STATUS_ONE = 2, RECEIPTS_STATUS_BAD = 3 };

enum {
    RECEIPTS_MESSAGE_OTHER = 0,
    RECEIPTS_MESSAGE_SESSION_LOST = 1,
    RECEIPTS_MESSAGE_ACCESS_DENIED = 2,
    RECEIPTS_MESSAGE_BAD_SIGNATURE = 3,
    RECEIPTS_MESSAGE_NO_SUCH_OPERATION = 4
};

enum { RECEIPTS_SHAPE_NONE = 0, RECEIPTS_SHAPE_OBJECT = 1, RECEIPTS_SHAPE_ARRAY = 2, RECEIPTS_SHAPE_OTHER = 3 };

enum { RECEIPTS_ROW_GO_ON = 0, RECEIPTS_ROW_STOP = 1, RECEIPTS_ROW_FAIL = 2 };

enum { RECEIPTS_TAKE_SKIP = 0, RECEIPTS_TAKE_DONE = 1, RECEIPTS_TAKE_FAIL = 2 };

enum { RECEIPTS_SLICE_MORE = 0, RECEIPTS_SLICE_DONE = 1, RECEIPTS_SLICE_MALFORMED = 2, RECEIPTS_SLICE_REFUSED = 3 };

enum {
    RECEIPTS_ROW_UNKNOWN = 0,
    RECEIPTS_ROW_NORMAL = 1,
    RECEIPTS_ROW_DELETED = 2,
    RECEIPTS_ROW_POS_OPEN = 3,
    RECEIPTS_ROW_TEMP = 4
};

enum {
    RECEIPTS_KEY_ID,
    RECEIPTS_KEY_STATUS,
    RECEIPTS_KEY_TYPE,
    RECEIPTS_KEY_COMPLETE,
    RECEIPTS_KEY_POS_COMPLETE,
    RECEIPTS_KEY_CREATE,
    RECEIPTS_KEY_REGISTER,
    RECEIPTS_KEY_PAYED,
    RECEIPTS_OP_KEYS
};

typedef struct receipts_reader {
    jpull_t pull;
    jpull_tok_t token;
    core_str_t pending;
    char strings[ICASH_PARSE_RECEIPTS_STRING_BYTES];
} receipts_reader;

typedef struct receipts_survey {
    uint32_t total;
    uint8_t status;
    uint8_t message;
    uint8_t data;
    uint8_t list;
    uint8_t total_ok;
    uint8_t reserved[3];
} receipts_survey;

typedef struct receipts_verdict {
    icash_done done;
    uint8_t outcome;
    uint8_t reserved[7];
} receipts_verdict;

typedef struct receipts_op_row {
    uint32_t receipt;
    uint32_t reg_id;
    int64_t complete_utc;
    int64_t pos_complete_utc;
    int64_t create_utc;
    int64_t payed_cents;
    uint8_t status;
    uint8_t kind;
    bool receipt_ok;
    bool reg_ok;
    bool complete_ok;
    bool pos_complete_ok;
    bool create_ok;
    bool bad;
} receipts_op_row;

typedef struct receipts_receipt_row {
    receipts_op_row base;
    int64_t cash;
    int64_t card;
    int64_t other;
    int64_t tip;
    bool bad;
} receipts_receipt_row;

typedef struct receipts_payment {
    int64_t sum;
    uint32_t type;
    bool type_ok;
    bool sum_ok;
} receipts_payment;

typedef struct receipts_line {
    int64_t quantity;
    int64_t price;
    bool normal;
    bool tip;
    bool quantity_ok;
    bool price_ok;
} receipts_line;

typedef struct receipts_chunk {
    uint32_t ids[ICASH_LISTED_IDS];
    uint32_t prev;
    uint32_t last;
    uint8_t listing;
    uint8_t count;
    bool unsorted;
} receipts_chunk;

typedef struct receipts_run receipts_run;

typedef struct receipts_fields {
    const char *const *keys;
    uint8_t count;
    uint8_t (*field)(receipts_run *run, uint8_t key, jpull_kind_t kind);
} receipts_fields;

struct receipts_run {
    receipts_reader reader;
    receipts_survey survey;
    icash_arg arg;
    icash_done done;
    receipts_chunk chunk;
    receipts_receipt_row row;
    receipts_payment payment;
    receipts_line line;
    outcall_result base;
    receipts_verdict verdict;
    ev_out *out;
    const icash_parse_receipts_tills *tills;
    uint64_t shift;
    int64_t newest_utc;
    uint32_t last_read;
    uint32_t from_row;
    uint32_t from_offset;
    uint32_t row_offset;
    uint32_t next_offset;
    uint32_t commands;
    uint32_t emitted[RECEIPTS_KINDS];
    uint16_t operation;
    uint8_t ended;
    bool resumed;
    bool total_ok;
    bool stopped;
    bool failed;
};

typedef struct receipts_room {
    receipts_run run;
    icash_parse_receipts_receipts after;
    ev_head head;
} receipts_room;

_Static_assert(sizeof(receipts_room) <= sizeof(icash_parse_receipts_scratch), "the run and a copy of the receipts fit the scratch");

bool icash_parse_receipts_digits(core_str_t text, uint32_t *value);
bool icash_parse_receipts_cents(core_str_t text, int64_t *cents);
bool icash_parse_receipts_units(core_str_t text, int64_t *units);
bool icash_parse_receipts_text_is(core_str_t text, const char *literal);
int32_t icash_parse_receipts_clamp(int64_t value);
uint8_t icash_parse_receipts_message_class(core_str_t text);
bool icash_parse_receipts_local_utc(core_str_t text, int64_t *utc);

bool icash_parse_receipts_reader_open(receipts_reader *reader, core_str_t body);
bool icash_parse_receipts_reader_resume(receipts_reader *reader, core_str_t body, uint32_t offset);
jpull_kind_t icash_parse_receipts_reader_next(receipts_reader *reader);
bool icash_parse_receipts_reader_skip(receipts_reader *reader, jpull_kind_t first);
uint8_t icash_parse_receipts_key_index(const jpull_tok_t *token, const char *const *keys, uint8_t count);
bool icash_parse_receipts_value_u32(const receipts_reader *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value);
bool icash_parse_receipts_value_cents(const receipts_reader *reader, jpull_kind_t kind, int64_t *cents);
bool icash_parse_receipts_value_string(const receipts_reader *reader, jpull_kind_t kind, core_str_t *text);
uint32_t icash_parse_receipts_prefix_bytes(void);

bool icash_parse_receipts_survey(receipts_reader *reader, core_str_t body, receipts_survey *survey);

bool icash_parse_receipts_to_data(receipts_reader *reader, jpull_kind_t *kind);
bool icash_parse_receipts_members(receipts_run *run, const receipts_fields *fields, bool *repeated);
bool icash_parse_receipts_walk_rows(receipts_run *run, const receipts_fields *fields);
bool icash_parse_receipts_issue(receipts_run *run, uint8_t which, const void *record);
bool icash_parse_receipts_room(const receipts_run *run, uint32_t puts, uint32_t listed);

uint8_t icash_parse_receipts_op_field(receipts_run *run, uint8_t key, jpull_kind_t kind);
uint8_t icash_parse_receipts_register_of(const icash_parse_receipts_tills *tills, const receipts_op_row *row);
bool icash_parse_receipts_kind_ok(const receipts_op_row *row);
bool icash_parse_receipts_pay_type_in(const uint32_t *ids, uint8_t count, uint32_t value);
int32_t icash_parse_receipts_night(int64_t utc);

bool icash_parse_receipts_chunk_add(receipts_run *run, uint32_t receipt);
bool icash_parse_receipts_chunk_flush(receipts_run *run, bool end);
uint8_t icash_parse_receipts_listing(receipts_run *run);
uint8_t icash_parse_receipts_listing_row(receipts_run *run, bool repeated);
uint8_t icash_parse_receipts_receipt(receipts_run *run);

const icash_parse_receipts_tills *icash_parse_receipts_tills_of(const ev_view *view);
bool icash_parse_receipts_walk_in_ranges(const icash_parse_receipts_walk *walk);
bool icash_parse_receipts_put_result(ev_out *out, const outcall_result *event);
bool icash_parse_receipts_put_next(ev_out *out, const icash_parse_next *event);

void icash_parse_receipts_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
bool icash_parse_receipts_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_parse_receipts_slice_decide(const ev_view *view, const ev_head *head, const icash_parse_slice *event, ev_out *out);
void icash_parse_receipts_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);
void icash_parse_receipts_run_open(receipts_run *run, ev_out *out, uint16_t operation, const uint8_t arg[ICASH_ARG_BYTES]);
uint8_t icash_parse_receipts_slice(receipts_run *run, core_str_t body);

void icash_parse_receipts_verdict_of(uint8_t answer, uint8_t outcome, receipts_verdict *verdict);
void icash_parse_receipts_http(uint16_t status, receipts_verdict *verdict);
uint8_t icash_parse_receipts_driver_outcome(uint8_t outcome);
void icash_parse_receipts_error(const receipts_survey *survey, receipts_verdict *verdict);

const icash_parse_receipts_go *icash_parse_receipts_go_of(const icash_parse_receipts_receipts *receipts,
                                                          uint64_t go_seq);
bool icash_parse_receipts_is_list(uint16_t operation);
bool icash_parse_receipts_is_mine(uint16_t operation);
bool icash_parse_receipts_emit_verdict(ev_out *out, const outcall_result *base, const receipts_verdict *verdict);
bool icash_parse_receipts_conclude(ev_out *out, const icash_parse_receipts_walk *walk, const outcall_result *base,
                                   const receipts_run *run);

#endif
