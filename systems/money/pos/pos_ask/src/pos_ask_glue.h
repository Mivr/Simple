#ifndef SYSTEMS_MONEY_POS_POS_ASK_SRC_POS_ASK_GLUE_H
#define SYSTEMS_MONEY_POS_POS_ASK_SRC_POS_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/argpick/argpick.h"
#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"
#include "systems/money/pos/pos_ask/pos_ask.h"

enum { POS_ASK_PRODUCTS_BYTES = sizeof(pos_answered_products), POS_ASK_CATEGORIES_BYTES = sizeof(pos_answered_categories) };

typedef struct pos_ask_run {
    const call_request *call;
    args_reader *reader;
    const items_menu *menu;
    ev_out *out;
} pos_ask_run;

typedef struct pos_ask_product_fields {
    args_rc name_given;
    args_rc category_given;
    args_rc eur_given;
    args_rc cents_given;
    core_str_t name;
    args_ref category;
    int64_t euro_cents;
    uint64_t cents;
} pos_ask_product_fields;

bool pos_ask_emit_pos_request_add(ev_out *out, const pos_request_add *event);
bool pos_ask_emit_pos_request_change(ev_out *out, const pos_request_change *event);
bool pos_ask_emit_pos_request_category_add(ev_out *out, const pos_request_category_add *event);
bool pos_ask_emit_pos_request_category_change(ev_out *out, const pos_request_category_change *event);
bool pos_ask_emit_pos_request_category_discard(ev_out *out, const pos_request_category_discard *event);
unsigned char *pos_ask_emit_pos_answered_products(ev_out *out, const pos_answered_products *event, uint32_t tail_bytes);
unsigned char *pos_ask_emit_pos_answered_categories(ev_out *out, const pos_answered_categories *event,
                                                    uint32_t tail_bytes);
const items_menu *pos_ask_read_menu(const ev_view *view);

void pos_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

void pos_ask_list_products(const pos_ask_run *run);
void pos_ask_list_categories(const pos_ask_run *run);
void pos_ask_add_product(const pos_ask_run *run);
void pos_ask_update_product(const pos_ask_run *run);
void pos_ask_remove_product(const pos_ask_run *run);
void pos_ask_restore_product(const pos_ask_run *run);
void pos_ask_get_product_change(const pos_ask_run *run);
void pos_ask_add_category(const pos_ask_run *run);
void pos_ask_update_category(const pos_ask_run *run);
void pos_ask_remove_category(const pos_ask_run *run);

void pos_ask_refuse(const pos_ask_run *run);
void pos_ask_answer_products(const pos_ask_run *run, pos_answered_products *answered, core_str_t text);
void pos_ask_answer_categories(const pos_ask_run *run, pos_answered_categories *answered);
void pos_ask_broken(const call_request *call, ev_out *out);

extern const args_field pos_ask_name_required;
extern const args_field pos_ask_name_optional;
extern const args_field pos_ask_category_required;
extern const args_field pos_ask_category_optional;
extern const args_field pos_ask_product_required;
extern const args_field pos_ask_product_optional;
extern const args_field pos_ask_order_field;

args_rc pos_ask_name(const pos_ask_run *run, const args_field *field, core_str_t *name);
void pos_ask_prices(const pos_ask_run *run, pos_ask_product_fields *fields);
bool pos_ask_one_price(const pos_ask_run *run, const pos_ask_product_fields *fields);
uint32_t pos_ask_find_product(const pos_ask_run *run, uint64_t product);
uint32_t pos_ask_find_category(const pos_ask_run *run, const args_ref *category);
void pos_ask_copy_name(char name[POS_NAME_BYTES], core_str_t text);

#endif
