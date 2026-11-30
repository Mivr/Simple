#ifndef SYSTEMS_CLUB_ICASH_ICASHWIRE_SRC_ICASHWIRE_INTERNAL_H
#define SYSTEMS_CLUB_ICASH_ICASHWIRE_SRC_ICASHWIRE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/club/icash/icashwire/icashwire.h"
#include "systems/club/money/sales/sales.h"
#include "systems/club/pos/catalog/catalog.h"

enum {
    ICASH_LOCAL_TEXT_BYTES = 19,
    ICASH_SIGNATURE_BYTES = 64,
    ICASH_REASON_BYTES = POS_REASON_BYTES,
    ICASH_ROW_KEYS_MAX = 32,
    ICASH_GROUPS_PUT_CAP = ICASH_PAGE_ROWS * POS_ITEM_GROUPS,
    ICASH_FROM_DAY_NONE = -1
};

typedef enum {
    ICASH_TAKE_SKIP = 0,
    ICASH_TAKE_DONE = 1,
    ICASH_TAKE_FAIL = 2
} icash_take_t;

typedef enum {
    ICASH_TOP_STATUS_MISSING = 0,
    ICASH_TOP_STATUS_ZERO = 1,
    ICASH_TOP_STATUS_ONE = 2,
    ICASH_TOP_STATUS_BAD = 3
} icash_top_status_t;

typedef enum {
    ICASH_MESSAGE_OTHER = 0,
    ICASH_MESSAGE_SESSION_LOST = 1,
    ICASH_MESSAGE_ACCESS_DENIED = 2,
    ICASH_MESSAGE_BAD_SIGNATURE = 3,
    ICASH_MESSAGE_SORT_REFUSED = 4
} icash_message_t;

typedef enum {
    ICASH_SHAPE_NONE = 0,
    ICASH_SHAPE_OBJECT = 1,
    ICASH_SHAPE_ARRAY = 2,
    ICASH_SHAPE_OTHER = 3
} icash_shape_t;

typedef enum {
    ICASH_PAGE_MORE = 0,
    ICASH_PAGE_COMPLETE = 1,
    ICASH_PAGE_END_UNKNOWN = 2,
    ICASH_PAGE_EMPTY_EARLY = 3
} icash_page_t;

typedef enum {
    ICASH_MODE_MISSING = 0,
    ICASH_MODE_CREATED = 1,
    ICASH_MODE_UPDATED = 2,
    ICASH_MODE_OTHER = 3
} icash_mode_t;

typedef enum {
    ICASH_ROW_STATUS_UNKNOWN = 0,
    ICASH_ROW_STATUS_NORMAL = 1,
    ICASH_ROW_STATUS_DELETED = 2,
    ICASH_ROW_STATUS_POS_OPEN = 3,
    ICASH_ROW_STATUS_TEMP = 4
} icash_row_status_t;

typedef struct {
    bool negative;
    uint64_t whole;
    uint32_t micro;
} icash_decimal_t;

typedef struct {
    core_str_t key;
    core_str_t secret;
    core_str_t user;
    core_str_t warehouse;
    int32_t from_day;
} icash_creds_t;

typedef struct {
    core_buf_t *buf;
    bool first;
} icash_form_t;

typedef struct {
    jpull_t pull;
    jpull_tok_t tok;
} icash_reader_t;

typedef struct {
    uint8_t status;
    uint8_t message;
    uint8_t data;
    uint8_t list;
    bool total_ok;
    uint8_t ses_len;
    uint8_t reason_len;
    uint8_t mode;
    uint32_t total;
    uint32_t sale_item_id;
    uint32_t group_id;
    char ses[ICASH_SES_BYTES];
    char reason[ICASH_REASON_BYTES];
} icash_survey_t;

typedef struct {
    icash_reader_t reader;
    icash_session_t *session;
    const club_commands_t *out;
    icash_arg_t arg;
    icash_done_t done;
    core_arena_t *arena;
    void *pass;
    bool failed;
} icash_walk_t;

typedef struct {
    const char *const *keys;
    uint8_t n_keys;
    icash_take_t (*field)(icash_walk_t *walk, void *row, uint8_t key, jpull_kind_t kind);
} icash_fields_t;

typedef struct {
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
} icash_op_row_t;

typedef struct {
    uint32_t ids[ICASH_LISTED_IDS];
    uint32_t prev;
    uint32_t last;
    uint8_t pass;
    uint8_t count;
    bool unsorted;
} icash_chunk_t;

bool icash_decimal_read(core_str_t text, icash_decimal_t *out);
bool icash_units5(core_str_t text, int64_t *units);
bool icash_digits_u32(core_str_t text, uint32_t *value);
bool icash_strict_id(core_str_t text, uint32_t *value);
bool icash_next_part(core_str_t *rest, core_str_t *part);
bool icash_text_is(core_str_t text, const char *literal);
bool icash_text_starts(core_str_t text, const char *literal);
int32_t icash_clamp_i32(int64_t value);
int64_t icash_add_capped(int64_t sum, int64_t value);
bool icash_copy_cut(core_str_t text, char *dst, size_t cap, bool *cut);

bool icash_creds_load(const club_config_t *config, icash_creds_t *out);
bool icash_map_valid(const club_config_t *config);

bool icash_form_put(icash_form_t *form, const char *name, core_str_t value);
bool icash_form_u64(icash_form_t *form, const char *name, uint64_t value);
bool icash_form_cents(icash_form_t *form, const char *name, int32_t cents);
bool icash_body_op(icash_form_t *form, uint16_t operation, const icash_arg_t *arg, core_str_t ses, const char *from,
                   const pos_change_info_t *change);
bool icash_body_group(icash_form_t *form, uint16_t operation, core_str_t ses, const pos_category_push_t *push);

bool icash_group_write(uint16_t operation);
bool icash_group_push_ok(const club_slices_t *slices, uint16_t operation, const icash_arg_t *arg,
                         pos_category_push_t *out);

bool icash_reader_open(icash_reader_t *reader, core_str_t body, char *scratch);
jpull_kind_t icash_reader_next(icash_reader_t *reader);
bool icash_reader_skip(icash_reader_t *reader, jpull_kind_t first);
uint8_t icash_key_index(const jpull_tok_t *tok, const char *const *keys, uint8_t n_keys);
bool icash_value_u32(const icash_reader_t *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value);
bool icash_value_cents(const icash_reader_t *reader, jpull_kind_t kind, int64_t *cents);
bool icash_value_string(const icash_reader_t *reader, jpull_kind_t kind, core_str_t *text);

uint8_t icash_message_class(core_str_t text);
bool icash_survey(icash_reader_t *reader, core_str_t body, char *scratch, icash_survey_t *out);

void *icash_walk_alloc(icash_walk_t *walk, size_t bytes);
bool icash_walk_object(icash_walk_t *walk, void *row, const icash_fields_t *fields, bool *repeated);
bool icash_walk_to_data(icash_walk_t *walk, jpull_kind_t *kind);
bool icash_walk_list(icash_walk_t *walk, void *row, size_t row_bytes, const icash_fields_t *fields,
                     void (*row_end)(icash_walk_t *walk, void *row, bool repeated));
bool icash_walk_list_all(icash_walk_t *walk, void *row, size_t row_bytes, const icash_fields_t *fields,
                         void (*row_end)(icash_walk_t *walk, void *row, bool repeated));
bool icash_last_page(const icash_walk_t *walk, const icash_survey_t *survey);
icash_page_t icash_list_page(const icash_walk_t *walk, const icash_survey_t *survey);

bool icash_issue(icash_walk_t *walk, uint16_t type, const void *payload, size_t bytes);
bool icash_issue_failure(icash_walk_t *walk, uint16_t type, const char *reason, size_t len);
bool icash_chunk_add(icash_walk_t *walk, icash_chunk_t *chunk, uint32_t receipt);
bool icash_chunk_flush(icash_walk_t *walk, icash_chunk_t *chunk, bool end);

extern const icash_fields_t icash_op_fields;
icash_take_t icash_op_field(icash_walk_t *walk, icash_op_row_t *row, uint8_t key, jpull_kind_t kind);
uint8_t icash_register_of(const icash_map_t *map, const icash_op_row_t *row);
bool icash_row_kind_ok(const icash_op_row_t *row);

bool icash_parse_items(icash_walk_t *walk, const icash_survey_t *survey);
bool icash_parse_completed(icash_walk_t *walk, const icash_survey_t *survey);
bool icash_parse_deleted(icash_walk_t *walk, const icash_survey_t *survey);
bool icash_parse_open(icash_walk_t *walk, const icash_survey_t *survey);
bool icash_parse_receipt(icash_walk_t *walk, bool data_is_object);
bool icash_parse_groups(icash_walk_t *walk, const icash_survey_t *survey);
uint8_t icash_group_answer(icash_walk_t *walk, uint16_t operation, const icash_survey_t *survey);

#endif
