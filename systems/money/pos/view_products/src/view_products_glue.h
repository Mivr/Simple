#ifndef SYSTEMS_MONEY_POS_VIEW_PRODUCTS_SRC_VIEW_PRODUCTS_GLUE_H
#define SYSTEMS_MONEY_POS_VIEW_PRODUCTS_SRC_VIEW_PRODUCTS_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/view_products/view_products.h"

typedef struct {
    const pos_answered_products *answered;
    const items_menu *menu;
    view_products_scratch *scratch;
    core_str_t text;
} view_products_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_products_plan;

typedef void (*view_products_line_fn)(rows *builder, const view_products_subject *subject, uint32_t item);

typedef struct {
    const view_products_subject *subject;
    view_products_line_fn put;
    const uint32_t *ids;
    size_t from;
    size_t count;
} view_products_run;

const items_menu *view_products_read_menu(const ev_view *view);
unsigned char *view_products_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
void view_products_on_answered(const ev_view *view, const ev_head *head, const pos_answered_products *event, ev_out *out);
view_products_plan view_products_plan_for(const view_products_subject *subject, uint32_t tail_bytes);

void view_products_put_user(rows *builder, uint8_t key, core_str_t text);
void view_products_put_number(rows *builder, uint64_t value);
void view_products_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_products_put_price(rows *builder, int32_t cents);
void view_products_put_product_id(rows *builder, uint32_t pos_id, uint32_t key);
void view_products_put_category_id(rows *builder, uint32_t group);
void view_products_put_group(rows *builder, const items_menu *menu, uint32_t group);
void view_products_put_category(rows *builder, const items_menu *menu, const items_view *shown);
void view_products_put_reason(rows *builder, core_str_t reason);
void view_products_put_product_line(rows *builder, const items_menu *menu, const items_view *shown);
void view_products_put_key_line(rows *builder, const items_menu *menu, uint32_t key);
void view_products_put_requested(rows *builder, const items_menu *menu, const items_change_info *change);
void view_products_put_refusal(rows *builder, const view_products_subject *subject);

size_t view_products_put_lines(rows *builder, const view_products_run *run);
void view_products_put_more(rows *builder, size_t left, size_t next, const char *tail);
void view_products_put_key_row(rows *builder, const view_products_subject *subject, uint32_t key);

void view_products_fill_list(rows *builder, const void *subject);
void view_products_fill_change(rows *builder, const void *subject);
void view_products_fill_changed(rows *builder, const void *subject);
void view_products_fill_unchanged(rows *builder, const void *subject);
void view_products_fill_dropped(rows *builder, const void *subject);
void view_products_fill_refused(rows *builder, const void *subject);
void view_products_fill_text(rows *builder, const void *subject);
void view_products_fill_broken(rows *builder, const void *subject);

#endif
