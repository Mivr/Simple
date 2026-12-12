#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_SRC_ICASH_PARSE_MENU_PART_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_PARSE_MENU_SRC_ICASH_PARSE_MENU_PART_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"
#include "systems/outside/icash/icash_parse_menu/src/icash_parse_menu_glue.h"
#include "systems/outside/icash/icash_text/icash_text.h"

enum {
    MENU_KIND_PUT_GROUP = 0,
    MENU_KIND_PUT_ITEM = 1,
    MENU_KIND_PUT_ITEM_NAME = 2,
    MENU_KIND_PULL_COMPLETE = 3,
    MENU_KIND_PUT_CATEGORY_NAME = 4,
    MENU_KIND_PUT_CATEGORY = 5,
    MENU_KIND_CATEGORIES_COMPLETE = 6,
    MENU_KINDS = 7
};

enum { MENU_STATUS_MISSING = 0, MENU_STATUS_ZERO = 1, MENU_STATUS_ONE = 2, MENU_STATUS_BAD = 3 };

enum {
    MENU_MESSAGE_OTHER = 0,
    MENU_MESSAGE_SESSION_LOST = 1,
    MENU_MESSAGE_ACCESS_DENIED = 2,
    MENU_MESSAGE_BAD_SIGNATURE = 3,
    MENU_MESSAGE_SORT_REFUSED = 4
};

enum { MENU_SHAPE_NONE = 0, MENU_SHAPE_OBJECT = 1, MENU_SHAPE_ARRAY = 2, MENU_SHAPE_OTHER = 3 };

enum { MENU_MODE_MISSING = 0, MENU_MODE_CREATED = 1, MENU_MODE_UPDATED = 2, MENU_MODE_OTHER = 3 };

enum { MENU_PAGE_MORE = 0, MENU_PAGE_COMPLETE = 1, MENU_PAGE_END_UNKNOWN = 2, MENU_PAGE_EMPTY_EARLY = 3 };

enum { MENU_ROW_GO_ON = 0, MENU_ROW_STOP = 1, MENU_ROW_FAIL = 2 };

enum { MENU_SLICE_MORE = 0, MENU_SLICE_DONE = 1, MENU_SLICE_MALFORMED = 2, MENU_SLICE_REFUSED = 3 };

typedef struct menu_reader {
    jpull_t pull;
    jpull_tok_t token;
    char strings[ICASH_PARSE_MENU_STRING_BYTES];
} menu_reader;

typedef struct menu_survey {
    uint32_t total;
    uint32_t sale_item_id;
    uint32_t group_id;
    uint8_t status;
    uint8_t message;
    uint8_t data;
    uint8_t list;
    uint8_t total_ok;
    uint8_t mode;
    uint8_t reason_len;
    uint8_t reserved;
    char reason[ICASH_REASON_BYTES];
} menu_survey;

typedef struct menu_verdict {
    icash_done done;
    uint8_t outcome;
    uint8_t refusal;
    uint8_t reserved[6];
    char reason[ICASH_REASON_BYTES];
} menu_verdict;

typedef struct menu_item_names {
    char whole[POS_NAME_BYTES];
    char part[POS_ITEM_GROUPS][POS_NAME_BYTES];
    uint32_t parts;
    bool whole_cut;
    bool part_cut[POS_ITEM_GROUPS];
} menu_item_names;

typedef struct menu_item_row {
    uint32_t pos_id;
    uint32_t tax_group;
    uint32_t unit;
    uint32_t groups[POS_ITEM_GROUPS];
    uint32_t ids;
    int64_t price_cents;
    uint32_t have;
    uint8_t status;
    uint8_t forbid;
    bool bad;
    bool pos_id_ok;
    bool name_ok;
    bool name_cut;
    bool inv_cut;
    char name[POS_NAME_BYTES];
    char inv[POS_INV_BYTES];
    menu_item_names names;
} menu_item_row;

typedef struct menu_group_row {
    uint32_t group;
    uint32_t stand;
    int32_t order;
    uint32_t have;
    bool id_ok;
    bool bad;
    bool extras;
    bool name_cut;
    bool stand_cut;
    char name[POS_NAME_BYTES];
    char stand_name[POS_STAND_BYTES];
} menu_group_row;

typedef struct menu_order {
    uint32_t prev;
    uint32_t largest;
    uint32_t put_groups[ICASH_PARSE_MENU_GROUPS_PUT_CAP];
    uint32_t put_count;
    bool unsorted;
} menu_order;

typedef struct menu_mark {
    uint32_t prev;
    uint32_t largest;
    uint32_t put_count;
    bool unsorted;
} menu_mark;

typedef struct menu_run menu_run;

typedef struct menu_fields {
    const char *const *keys;
    uint8_t count;
    bool all_keys;
    void (*field)(menu_run *run, uint8_t key, jpull_kind_t kind);
    uint8_t (*row_end)(menu_run *run, bool repeated);
} menu_fields;

struct menu_run {
    menu_reader reader;
    menu_survey survey;
    icash_arg arg;
    icash_done done;
    menu_order order;
    menu_item_row item;
    menu_group_row group;
    outcall_result base;
    menu_verdict verdict;
    ev_out *out;
    uint32_t from_row;
    uint32_t from_offset;
    uint32_t row_offset;
    uint32_t next_offset;
    uint32_t commands;
    uint32_t emitted[MENU_KINDS];
    uint16_t operation;
    uint8_t ended;
    bool stopped;
    bool failed;
};

typedef struct menu_room {
    menu_run run;
    icash_parse_menu_menu after;
    ev_head head;
} menu_room;

_Static_assert(sizeof(menu_room) <= sizeof(icash_parse_menu_scratch), "the run and a copy of the menu fit the scratch");

bool icash_parse_menu_text_is(core_str_t text, const char *literal);
int32_t icash_parse_menu_clamp(int64_t value);
uint8_t icash_parse_menu_message_class(core_str_t text);
uint8_t icash_parse_menu_reason(core_str_t text, char reason[ICASH_REASON_BYTES]);

bool icash_parse_menu_reader_open(menu_reader *reader, core_str_t body);
jpull_kind_t icash_parse_menu_reader_next(menu_reader *reader);
bool icash_parse_menu_reader_skip(menu_reader *reader, jpull_kind_t first);
uint8_t icash_parse_menu_key_index(const jpull_tok_t *token, const char *const *keys, uint8_t count);
bool icash_parse_menu_value_u32(const menu_reader *reader, jpull_kind_t kind, bool zero_ok, uint32_t *value);
bool icash_parse_menu_value_cents(const menu_reader *reader, jpull_kind_t kind, int64_t *cents);
bool icash_parse_menu_value_string(const menu_reader *reader, jpull_kind_t kind, core_str_t *text);
bool icash_parse_menu_value_blank(const menu_reader *reader, jpull_kind_t kind);
bool icash_parse_menu_value_zero(const menu_reader *reader, jpull_kind_t kind);

bool icash_parse_menu_survey(menu_reader *reader, core_str_t body, menu_survey *survey);

bool icash_parse_menu_walk_rows(menu_run *run, const menu_fields *fields);
bool icash_parse_menu_emitting(const menu_run *run);
bool icash_parse_menu_room(const menu_run *run, const uint32_t needs[MENU_KINDS]);
bool icash_parse_menu_issue(menu_run *run, uint8_t which, const void *record);
uint32_t icash_parse_menu_note_id(menu_order *order, uint32_t number);
menu_mark icash_parse_menu_mark(const menu_order *order);
void icash_parse_menu_back_to(menu_order *order, const menu_mark *mark);
uint8_t icash_parse_menu_page_of(const menu_run *run);
uint32_t icash_parse_menu_listed_count(const menu_run *run);

uint8_t icash_parse_menu_items(menu_run *run);
uint8_t icash_parse_menu_groups(menu_run *run);
void icash_parse_menu_run_open(menu_run *run, ev_out *out, uint16_t operation, const uint8_t arg[ICASH_ARG_BYTES]);
uint8_t icash_parse_menu_slice(menu_run *run, core_str_t body);

void icash_parse_menu_verdict_of(uint8_t answer, uint8_t outcome, menu_verdict *verdict);
void icash_parse_menu_http(uint16_t status, menu_verdict *verdict);
uint8_t icash_parse_menu_driver_outcome(uint8_t outcome);
void icash_parse_menu_error(uint16_t operation, const menu_survey *survey, menu_verdict *verdict);
void icash_parse_menu_write(uint16_t operation, const icash_arg *arg, const menu_survey *survey, menu_verdict *verdict);
void icash_parse_menu_login(const outcall_answered *event, const unsigned char *tail, uint32_t tail_bytes,
                            menu_verdict *verdict);

const icash_parse_menu_go *icash_parse_menu_go_of(const icash_parse_menu_menu *menu, uint64_t go_seq);
bool icash_parse_menu_is_list(uint16_t operation);
bool icash_parse_menu_is_write(uint16_t operation);
bool icash_parse_menu_is_mine(uint16_t operation);
bool icash_parse_menu_emit_verdict(ev_out *out, const outcall_result *base, const menu_verdict *verdict, uint32_t call);
bool icash_parse_menu_conclude(ev_out *out, const icash_parse_menu_walk *walk, const outcall_result *base,
                               const menu_run *run);
bool icash_parse_menu_walk_in_ranges(const icash_parse_menu_walk *walk);
bool icash_parse_menu_put_result(ev_out *out, const outcall_result *event);
bool icash_parse_menu_put_next(ev_out *out, const icash_parse_next *event);

void icash_parse_menu_answered_decide(const ev_view *view, const ev_head *head, const outcall_answered *event, ev_out *out);
bool icash_parse_menu_tick_decide(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void icash_parse_menu_slice_decide(const ev_view *view, const ev_head *head, const icash_parse_slice *event, ev_out *out);
void icash_parse_menu_refused_decide(const ev_view *view, const ev_head *head, const ev_step_refused *event, ev_out *out);

#endif
