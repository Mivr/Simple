#ifndef POSTOOL_TESTS_PTFX_H
#define POSTOOL_TESTS_PTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/pos/postool/postool.h"

enum {
    PTFX_COCKTAILS = 5,
    PTFX_HOT = 7,
    PTFX_SOFT = 9,
    PTFX_DOOR = 12,
    PTFX_SPECIALS = 15,
    PTFX_TAX = 2,
    PTFX_UNIT = 1,
    PTFX_STAND = 3,
    PTFX_TEXT_CAP = 32768
};

enum {
    PTFX_LIST_PRODUCTS = 0,
    PTFX_LIST_CATEGORIES,
    PTFX_ADD_PRODUCT,
    PTFX_UPDATE_PRODUCT,
    PTFX_REMOVE_PRODUCT,
    PTFX_RESTORE_PRODUCT,
    PTFX_GET_PRODUCT_CHANGE,
    PTFX_ADD_CATEGORY,
    PTFX_UPDATE_CATEGORY,
    PTFX_REMOVE_CATEGORY,
    PTFX_TOOLS
};

typedef enum { PTFX_SINK_HUB = 0, PTFX_SINK_FAILS, PTFX_SINK_SILENT, PTFX_SINK_REJECTS } ptfx_sink_t;

bool ptfx_open(void);
void ptfx_menu(void);
void ptfx_group(uint32_t group, const char *name);
pos_put_item_t ptfx_put_of(uint32_t pos_id, int32_t price_cents, uint32_t group);
void ptfx_put(const pos_put_item_t *put, const char *name);
void ptfx_item(uint32_t pos_id, int32_t price_cents, uint32_t group, const char *name);
void ptfx_pull_complete(uint32_t last_pos_id, uint32_t count);
void ptfx_done(uint32_t change, uint32_t rev, uint32_t pos_id);
void ptfx_refused(uint32_t change, uint32_t rev, const char *reason);

pos_put_category_t ptfx_category_of(uint32_t group, uint32_t prev_group, int32_t order);
void ptfx_category_name(uint32_t group, const char *name);
void ptfx_put_category(const pos_put_category_t *put);
void ptfx_category(uint32_t group, uint32_t prev_group, int32_t order, const char *name);
void ptfx_categories_complete(uint32_t last_group, uint32_t count);
void ptfx_category_done(uint32_t change, uint32_t rev, uint32_t group);
void ptfx_category_refused(uint32_t change, uint32_t rev, const char *reason);
void ptfx_list_menu(void);

size_t ptfx_failures(void);

void ptfx_use_sink(ptfx_sink_t sink, uint8_t reason, uint32_t other);
void ptfx_hide_catalog(void);

bool ptfx_call(unsigned tool, const char *args);
bool ptfx_call_with_text(unsigned tool, const char *args, size_t text_cap);
const char *ptfx_text(void);
bool ptfx_error(void);
bool ptfx_parsed(void);

const pos_slice_t *ptfx_catalog(void);
size_t ptfx_logged(void);
uint16_t ptfx_fact_type(size_t index);
pos_change_set_t ptfx_change_set(size_t index);
pos_rejected_t ptfx_rejected(size_t index);
uint32_t ptfx_key(uint32_t pos_id);
#endif
