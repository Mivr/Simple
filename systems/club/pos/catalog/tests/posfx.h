#ifndef CATALOG_TESTS_POSFX_H
#define CATALOG_TESTS_POSFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/club/pos/catalog/catalog.h"

enum { POSFX_LOG_CAP = 8192, POSFX_TAX = 2, POSFX_UNIT = 1 };

enum {
    POSFX_COCKTAILS = 5,
    POSFX_HOT = 7,
    POSFX_SOFT = 9,
    POSFX_GIN = 17,
    POSFX_ESPRESSO = 22,
    POSFX_LEMONADE = 30,
    POSFX_MOJITO = 41
};

ev_t posfx_ev(uint16_t type, const void *payload, size_t bytes);
unsigned posfx_react(const pos_slice_t *catalog, const ev_t *command);
unsigned posfx_send(pos_slice_t *catalog, const ev_t *command);
const ev_t *posfx_fact(unsigned index);
uint16_t posfx_type(unsigned index);
uint8_t posfx_reason(unsigned index);
pos_rejected_t posfx_rejected(unsigned index);

void posfx_log_reset(void);
unsigned posfx_logged(void);
uint16_t posfx_logged_type(unsigned index);
void posfx_replay(pos_slice_t *fresh);

pos_put_item_t posfx_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group);
pos_request_add_t posfx_add(const char *name, int32_t price_cents, uint32_t group);
pos_request_change_t posfx_rename(uint32_t key, const char *name);
pos_request_change_t posfx_reprice(uint32_t key, int32_t price_cents);
pos_request_change_t posfx_regroup(uint32_t key, uint32_t group);
pos_request_change_t posfx_sales(uint32_t key, uint8_t forbid);
void posfx_copy(char *field, size_t bytes, const char *text);

unsigned posfx_put_item(pos_slice_t *catalog, const pos_put_item_t *put);
unsigned posfx_put_name(pos_slice_t *catalog, uint32_t pos_id, const char *name);
unsigned posfx_put_group(pos_slice_t *catalog, uint32_t group, const char *name);
unsigned posfx_pull_complete(pos_slice_t *catalog, uint32_t last_pos_id, uint32_t count);
unsigned posfx_request_add(pos_slice_t *catalog, const pos_request_add_t *add);
unsigned posfx_request(pos_slice_t *catalog, const pos_request_change_t *request);
unsigned posfx_done(pos_slice_t *catalog, uint32_t change, uint32_t rev, uint32_t pos_id);
unsigned posfx_refused(pos_slice_t *catalog, uint32_t change, uint32_t rev, const char *reason);

void posfx_pull(pos_slice_t *catalog, uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group,
                const char *name);
void posfx_menu(pos_slice_t *catalog);

pos_view_t posfx_view(const pos_slice_t *catalog, uint32_t key);
pos_change_info_t posfx_change(const pos_slice_t *catalog, uint32_t key);
uint32_t posfx_key(const pos_slice_t *catalog, uint32_t pos_id);
uint8_t posfx_sale(const pos_slice_t *catalog, uint32_t key);
uint8_t posfx_sync(const pos_slice_t *catalog, uint32_t key);
uint8_t posfx_last(const pos_slice_t *catalog, uint32_t key);
uint8_t posfx_flags(const pos_slice_t *catalog, uint32_t key);
int32_t posfx_price(const pos_slice_t *catalog, uint32_t key);
bool posfx_named(const pos_slice_t *catalog, uint32_t key, const char *name);
bool posfx_inv_is(const pos_slice_t *catalog, uint32_t key, const char *inv);
uint8_t posfx_change_kind(const pos_slice_t *catalog, uint32_t key);
uint8_t posfx_change_state(const pos_slice_t *catalog, uint32_t key);
uint32_t posfx_change_rev(const pos_slice_t *catalog, uint32_t key);
uint8_t posfx_change_mask(const pos_slice_t *catalog, uint32_t key);
uint32_t posfx_change_pos_id(const pos_slice_t *catalog, uint32_t key);
bool posfx_is(core_str_t text, const char *expected);
rx_wiring_t posfx_wiring(void);
#endif
