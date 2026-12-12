#ifndef SYSTEMS_MONEY_BOOKS_MONTHCHECK_SRC_MONTHCHECK_INNER_H
#define SYSTEMS_MONEY_BOOKS_MONTHCHECK_SRC_MONTHCHECK_INNER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/books/monthcheck/src/monthcheck_glue.h"

enum {
    MONTHCHECK_EVENTS_PER_NIGHT = 4,
    MONTHCHECK_SHIFTS_PER_EVENT = 12,
    MONTHCHECK_MICROSECONDS = 1000000,
    MONTHCHECK_WORD_BITS = 64,
    MONTHCHECK_MONTHS_A_YEAR = 12,
    MONTHCHECK_FIRST_YEAR = 2000
};

typedef struct monthcheck_scope {
    const monthcheck_inputs *inputs;
    int32_t month;
    int32_t last_day;
    int32_t next_month;
} monthcheck_scope;

typedef struct monthcheck_month_raise {
    const char *lead;
    const char *rest;
    int64_t amount_cents;
    int32_t month;
    uint16_t kind;
    uint16_t reserved;
} monthcheck_month_raise;

typedef struct monthcheck_title {
    char text[NOTIFY_TITLE_MAX];
    uint32_t len;
} monthcheck_title;

typedef struct monthcheck_plan {
    notify_raise raise;
    monthcheck_title title;
} monthcheck_plan;

typedef enum { MONTHCHECK_SCENE_NONE = 0, MONTHCHECK_SCENE_UNKNOWN, MONTHCHECK_SCENE_OPEN } monthcheck_scene_state;

typedef struct monthcheck_scene {
    monthcheck_world world;
    int64_t now_s;
} monthcheck_scene;

typedef struct monthcheck_closing {
    monthcheck_inputs inputs;
    const books_monthend_close *event;
    ev_out *out;
    int64_t seconds;
} monthcheck_closing;

typedef struct monthcheck_tally {
    uint32_t staffed;
    uint32_t unfixed;
    int64_t pay_cents;
} monthcheck_tally;

typedef struct monthcheck_staffing {
    uint32_t staffed;
    uint32_t unstaffed_night;
    int32_t unstaffed_day;
    uint32_t unfixed;
    int32_t unfixed_day;
    int64_t pay_cents;
} monthcheck_staffing;

int64_t monthcheck_sum(int64_t left, int64_t right);
bool monthcheck_add(int64_t left, int64_t right, int64_t *sum);
bool monthcheck_subtract(int64_t left, int64_t right, int64_t *difference);
uint64_t monthcheck_magnitude(int64_t value);
bool monthcheck_month_first(int32_t month_day);
bool monthcheck_now_s(const ev_head *head, int64_t *now_s);
int64_t monthcheck_seconds(const ev_head *head);

uint32_t monthcheck_accounts_used(const bankbook_book *bank);
uint32_t monthcheck_lines_used(const bankbook_book *bank);
bool monthcheck_active(const bankbook_book *bank, uint32_t account, int32_t from_day, int32_t to_day);
recon_line monthcheck_recon_line(const bankbook_book *bank, uint32_t line);

bool monthcheck_inputs_of(const ev_view *view, monthcheck_inputs *inputs);
uint8_t monthcheck_close_decide(const monthcheck_closing *closing, books_monthend_closed *closed,
                                books_answered *answered);
bool monthcheck_scope_of(const monthcheck_inputs *inputs, int32_t month_day, monthcheck_scope *result);
bool monthcheck_waived(const monthcheck_scope *scope, uint8_t item, uint8_t subject, uint8_t report);
bool monthcheck_confirmed(const monthcheck_scope *scope, uint8_t item, int64_t after_s);
void monthcheck_open(monthcheck_item *item, uint8_t code, uint32_t subject);
void monthcheck_take_gap(monthcheck_item *item, const monthcheck_item *gap);
void monthcheck_not_set_up(const monthcheck_scope *scope, uint8_t code, monthcheck_item *item);
void monthcheck_settle(const monthcheck_scope *scope, uint8_t item_kind, bool used_waiver, monthcheck_item *item);
bool monthcheck_month_closed(const monthcheck_scope *scope);
bool monthcheck_any_account(const monthcheck_scope *scope);

bool monthcheck_account_failing(const monthcheck_scope *scope, uint32_t account, monthcheck_item *gap);
bool monthcheck_item_statements(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_device_failing(const monthcheck_scope *scope, uint8_t device, bool *waiver_used,
                               monthcheck_item *gap);
bool monthcheck_item_fiscal(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_item_invoices(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_open_money(const monthcheck_scope *scope, recon_open *result);
bool monthcheck_item_matched(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_item_cash(const monthcheck_scope *scope, monthcheck_item *item);
bool monthcheck_item_shifts(const monthcheck_scope *scope, monthcheck_item *item);
void monthcheck_tally_event(const money_venue_venue *venue, const money_venue_shifts_event *event,
                            monthcheck_tally *tally);
bool monthcheck_staffing_of(const monthcheck_scope *scope, monthcheck_staffing *result);
bool monthcheck_changed(const monthcheck_scope *scope);

bool monthcheck_pair_bit(uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES], uint32_t *bit);
bool monthcheck_free_pair(const monthcheck_raises *raises, uint16_t kind, const uint8_t subject[BOOKS_SUBJECT_BYTES]);
bool monthcheck_pending_room(const monthcheck_raises *raises);
const monthcheck_pending *monthcheck_pending_by_seq(const monthcheck_raises *raises, uint64_t seq);
void monthcheck_numbered_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], uint8_t number, int32_t month);
void monthcheck_month_subject(uint8_t subject[BOOKS_SUBJECT_BYTES], int32_t month);
bool monthcheck_plan_numbered(monthcheck_plan *plan, uint16_t kind, uint8_t number, int32_t month);
bool monthcheck_plan_month(monthcheck_plan *plan, const monthcheck_month_raise *month_raise);
void monthcheck_raise(ev_out *out, const monthcheck_plan *plan);

monthcheck_world monthcheck_world_of(const ev_view *view);
monthcheck_scene_state monthcheck_scene_of(const monthcheck_world *world, int64_t time_us, monthcheck_scene *scene);
bool monthcheck_next_raise(const monthcheck_scene *scene, monthcheck_plan *plan);
monthcheck_raises *monthcheck_book_after(ev_out *out, const monthcheck_raises *raises);
void monthcheck_post_step(const ev_view *view, const ev_head *head, const monthcheck_raises *after, ev_out *out);

#endif
