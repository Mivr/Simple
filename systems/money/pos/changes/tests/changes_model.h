#ifndef SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_MODEL_H
#define SYSTEMS_MONEY_POS_CHANGES_TESTS_CHANGES_MODEL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/money/pos/catalog/pos_catalog.h"
#include "systems/money/pos/items/items.h"

enum { MODEL_RECORDS = 16, MODEL_RECORD_BYTES = 128, MODEL_NONE = -1 };

typedef struct model_record {
    uint16_t kind;
    uint32_t bytes;
    unsigned char data[MODEL_RECORD_BYTES];
} model_record;

typedef struct model_outputs {
    uint32_t count;
    model_record records[MODEL_RECORDS];
} model_outputs;

typedef struct model_shown {
    uint32_t key;
    int32_t price_cents;
    char name[POS_NAME_BYTES];
    uint32_t groups[POS_ITEM_GROUPS];
    unsigned n_groups;
    unsigned sale;
} model_shown;

typedef struct model_scene {
    const items_menu *menu;
    uint16_t command;
    const call_request *call;
    model_outputs *out;
} model_scene;

enum { MODEL_SALE_ON = 0, MODEL_SALE_RETIRED = 1, MODEL_SALE_OFF = 2 };

void model_expect(uint16_t kind, const unsigned char *payload, const items_menu *menu, model_outputs *out);

void changes_model_push(model_outputs *out, uint16_t kind, const void *payload, uint32_t bytes);
void model_rejection(const model_scene *scene, const pos_rejected *rejected);

size_t changes_model_length(const char *text, size_t bytes);
bool model_valid_text(const char *text, size_t bytes);
bool model_request_name_ok(const char *name);
bool model_same_name(const char *left, const char *right, size_t bytes);
bool changes_model_zero(const void *bytes, size_t count);
bool model_inv_same(const char *left, const char *right);

int model_item_slot(const items_menu *menu, uint32_t key);
int model_pos_slot(const items_menu *menu, uint32_t pos_id);
int model_change_slot(const items_menu *menu, uint32_t change);
int model_change_of_key(const items_menu *menu, uint32_t key);
int model_group_slot(const items_menu *menu, uint32_t group);
int model_category_of_change(const items_menu *menu, uint32_t change);
bool model_in_item(const items_item *item, uint32_t group);
bool model_group_gone(const items_menu *menu, uint32_t group);
void model_shown_of(const items_item *item, const items_change *change, model_shown *shown);
uint32_t model_clash(const items_menu *menu, const model_shown *wanted);
uint32_t model_category_clash(const items_menu *menu, const char *name, int except);
void model_category_name(const items_menu *menu, int slot, char *name);
int model_evictable_group(const items_menu *menu);
bool model_category_order(const items_menu *menu, int slot, int32_t *order);

void changes_model_add(const model_scene *scene, const pos_request_add *add);
void model_change(const model_scene *scene, const pos_request_change *request);
void model_category_add(const model_scene *scene, const pos_request_category_add *add);
void model_category_change(const model_scene *scene, const pos_request_category_change *request);
void model_category_discard(const model_scene *scene, const pos_request_category_discard *discard);
void model_change_done(const model_scene *scene, const pos_change_done *done);
void model_change_refused(const model_scene *scene, const pos_failure *refused);
void model_category_done(const model_scene *scene, const pos_category_done *done);
void model_category_refused(const model_scene *scene, const pos_failure *refused);
void model_name_put(const model_scene *scene, const pos_group *put);
void model_listing(const model_scene *scene, const pos_put_category *put);
void model_complete(const model_scene *scene, const pos_categories_complete *done);

#endif
