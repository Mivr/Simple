#ifndef SYSTEMS_MONEY_POS_VIEW_CATEGORIES_SRC_VIEW_CATEGORIES_GLUE_H
#define SYSTEMS_MONEY_POS_VIEW_CATEGORIES_SRC_VIEW_CATEGORIES_GLUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/rows/rows.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/view_categories/view_categories.h"

typedef struct {
    const pos_answered_categories *answered;
    const items_menu *menu;
    view_categories_scratch *scratch;
    core_str_t text;
} view_categories_subject;

typedef struct {
    rows_fill_fn fill;
    uint8_t is_error;
    uint8_t reserved[7];
} view_categories_plan;

typedef void (*view_categories_line_fn)(rows *builder, const view_categories_subject *subject, uint32_t item);

typedef struct {
    const view_categories_subject *subject;
    view_categories_line_fn put;
    const uint32_t *ids;
    size_t from;
    size_t count;
} view_categories_run;

const items_menu *view_categories_read_menu(const ev_view *view);
unsigned char *view_categories_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
void view_categories_on_answered(const ev_view *view, const ev_head *head, const pos_answered_categories *event, ev_out *out);
view_categories_plan view_categories_plan_for(const view_categories_subject *subject, uint32_t tail_bytes);

void view_categories_put_user(rows *builder, uint8_t key, core_str_t text);
void view_categories_put_number(rows *builder, uint64_t value);
void view_categories_put_count(rows *builder, uint64_t count, const char *one, const char *many);
void view_categories_put_price(rows *builder, int32_t cents);
void view_categories_put_product_id(rows *builder, uint32_t pos_id, uint32_t key);
void view_categories_put_category_id(rows *builder, uint32_t group);
void view_categories_put_group(rows *builder, const items_menu *menu, uint32_t group);
void view_categories_put_reason(rows *builder, core_str_t reason);
void view_categories_put_product_line(rows *builder, const items_menu *menu, const items_view *shown);
void view_categories_put_key_line(rows *builder, const items_menu *menu, uint32_t key);

void view_categories_put_label(rows *builder, const items_category_info *info);
void view_categories_put_category_line(rows *builder, const items_category_info *info);
void view_categories_put_group_line(rows *builder, const items_menu *menu, uint32_t group);

size_t view_categories_put_lines(rows *builder, const view_categories_run *run);
void view_categories_put_key_row(rows *builder, const view_categories_subject *subject, uint32_t key);
void view_categories_put_more(rows *builder, size_t left, const char *tail);
void view_categories_put_refusal(rows *builder, const view_categories_subject *subject);

void view_categories_fill_list(rows *builder, const void *subject);
void view_categories_fill_changed(rows *builder, const void *subject);
void view_categories_fill_unchanged(rows *builder, const void *subject);
void view_categories_fill_dropped(rows *builder, const void *subject);
void view_categories_fill_refused(rows *builder, const void *subject);
void view_categories_fill_not_removable(rows *builder, const void *subject);
void view_categories_fill_text(rows *builder, const void *subject);
void view_categories_fill_broken(rows *builder, const void *subject);

#endif
