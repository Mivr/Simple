#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/icash/icashwire/tests/icashfx.h"

enum { FACTS_CAP = 64, HUB_BYTES = 131072, DRINKS = 9, COFFEE = 12, TAX = 2, UNIT = 1 };

static hub_t g_pos_hub;
static _Alignas(64) unsigned char g_pos_bytes[HUB_BYTES];
static ev_t g_pos_facts[FACTS_CAP];
static hub_memlog_t g_pos_log = {g_pos_facts, FACTS_CAP, 0, NULL, 0, 0, 0};
static bool g_pos_open;
static const club_module_t *const pos_modules[] = {&catalog_module};

static void copy_text(char *field, size_t bytes, const char *text) {
    size_t len = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, len < bytes ? len : bytes);
}

static void run(uint16_t type, const void *payload, size_t bytes) {
    ev_t command;
    hub_out_t out = hub_memlog_out(&g_pos_log);
    g_pos_log.n_facts = 0;
    if (!ev_put(&command, pos_type(type), payload, bytes)) return;
    if (hub_run(&g_pos_hub, &command, &out, NULL) != HUB_OK) g_pos_log.n_facts = 0;
}

pos_put_item_t icashfx_put_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, const char *inv) {
    pos_put_item_t put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.prev_pos_id = prev_pos_id;
    put.price_cents = price_cents;
    put.tax_group = TAX;
    put.unit = UNIT;
    copy_text(put.inv, sizeof put.inv, inv);
    return put;
}

pos_put_name_t icashfx_put_name(uint32_t pos_id, const char *name, uint8_t flags) {
    pos_put_name_t put;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.flags = flags;
    copy_text(put.name, sizeof put.name, name);
    return put;
}

pos_group_t icashfx_put_group(uint32_t group, const char *name, uint8_t flags) {
    pos_group_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.flags = flags;
    copy_text(put.name, sizeof put.name, name);
    return put;
}

static void put_menu_item(uint32_t pos_id, uint32_t group, const char *inv, const char *name) {
    pos_put_item_t item = icashfx_put_item(pos_id, pos_id, 650, inv);
    pos_put_name_t named = icashfx_put_name(pos_id, name, 0);
    item.groups[0] = group;
    item.n_groups = 1;
    run(POS_PUT_ITEM, &item, sizeof item);
    run(POS_PUT_ITEM_NAME, &named, sizeof named);
}

void icashfx_catalog_open(void) {
    pos_group_t drinks = icashfx_put_group(DRINKS, "Напитки", 0);
    pos_group_t coffee = icashfx_put_group(COFFEE, "Кафе", 0);
    g_pos_open = hub_open(&g_pos_hub, pos_modules, 1, g_pos_bytes, sizeof g_pos_bytes, NULL) == HUB_OK;
    run(POS_PUT_GROUP, &drinks, sizeof drinks);
    run(POS_PUT_GROUP, &coffee, sizeof coffee);
    put_menu_item(41, DRINKS, "1041", "Лимонада");
    put_menu_item(52, COFFEE, "1052", "Еспресо");
}

static const void *no_slice(void *ctx, uint8_t slice) {
    (void)ctx;
    (void)slice;
    return NULL;
}

club_slices_t icashfx_slices(void) {
    club_slices_t none = {NULL, no_slice};
    return g_pos_open ? hub_slices(&g_pos_hub) : none;
}

const pos_slice_t *icashfx_pos(void) {
    return g_pos_open ? hub_slice(&g_pos_hub, CLUB_SLICE_POS) : NULL;
}

static uint32_t last_change_set(void) {
    size_t index;
    pos_change_set_t set;
    for (index = 0; index < g_pos_log.n_facts; index++) {
        if (ev_get(&g_pos_facts[index], pos_type(POS_CHANGE_SET), &set, sizeof set)) return set.change;
    }
    return 0;
}

uint32_t icashfx_request_add(const char *name, int32_t price_cents) {
    return icashfx_request_add_in(name, price_cents, DRINKS);
}

uint32_t icashfx_request_add_in(const char *name, int32_t price_cents, uint32_t group) {
    pos_request_add_t add;
    memset(&add, 0, sizeof add);
    add.price_cents = price_cents;
    add.group = group;
    add.tax_group = TAX;
    add.unit = UNIT;
    copy_text(add.name, sizeof add.name, name);
    run(POS_REQUEST_ADD, &add, sizeof add);
    return last_change_set();
}

uint32_t icashfx_request_change(const pos_request_change_t *request) {
    run(POS_REQUEST_CHANGE, request, sizeof *request);
    return last_change_set();
}

uint32_t icashfx_key_of(uint32_t pos_id) {
    return pos_key_of_pos_id(icashfx_pos(), pos_id);
}

void icashfx_change_done(uint32_t change, uint32_t rev, uint32_t pos_id) {
    pos_change_done_t done = {change, rev, pos_id, 0};
    run(POS_CHANGE_DONE, &done, sizeof done);
}

void icashfx_change_refused(uint32_t change, uint32_t rev) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    run(POS_CHANGE_REFUSED, &failure, sizeof failure);
}

sales_receipt_t icashfx_receipt(uint32_t receipt, int64_t night_utc, uint8_t status, uint8_t kind, uint8_t reg) {
    sales_receipt_t put;
    memset(&put, 0, sizeof put);
    put.receipt = receipt;
    put.night = eutime_night(night_utc, CLUB_UTC_OFFSET_S);
    put.status = status;
    put.kind = kind;
    put.reg = reg;
    return put;
}

icash_listed_t icashfx_listed(uint8_t pass, uint32_t prev_id, uint8_t flags, const uint32_t *ids, uint8_t count) {
    icash_listed_t listed;
    memset(&listed, 0, sizeof listed);
    listed.pass = pass;
    listed.prev_id = prev_id;
    listed.flags = flags;
    listed.n = count;
    if (count > 0) memcpy(listed.ids, ids, count * sizeof ids[0]);
    return listed;
}

void icashfx_list_category(uint32_t group, const char *name, uint8_t name_flags, int32_t order, uint8_t flags) {
    pos_group_t named = icashfx_put_group(group, name, name_flags);
    pos_put_category_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.prev_group = group;
    put.order = order;
    put.flags = flags;
    run(POS_PUT_CATEGORY_NAME, &named, sizeof named);
    run(POS_PUT_CATEGORY, &put, sizeof put);
}

static uint32_t last_category_change(void) {
    size_t index;
    pos_category_change_set_t set;
    for (index = 0; index < g_pos_log.n_facts; index++) {
        if (ev_get(&g_pos_facts[index], pos_type(POS_CATEGORY_CHANGE_SET), &set, sizeof set)) return set.change;
    }
    return 0;
}

uint32_t icashfx_category_add(const char *name, uint16_t order, uint8_t mask) {
    pos_request_category_add_t add;
    memset(&add, 0, sizeof add);
    add.order = order;
    add.mask = mask;
    copy_text(add.name, sizeof add.name, name);
    run(POS_REQUEST_CATEGORY_ADD, &add, sizeof add);
    return last_category_change();
}

uint32_t icashfx_category_change(uint32_t group, const char *name, uint16_t order, uint8_t mask) {
    pos_request_category_change_t change;
    memset(&change, 0, sizeof change);
    change.group = group;
    change.order = order;
    change.mask = mask;
    if (name != NULL) copy_text(change.name, sizeof change.name, name);
    run(POS_REQUEST_CATEGORY_CHANGE, &change, sizeof change);
    return last_category_change();
}

void icashfx_category_done(uint32_t change, uint32_t rev, uint32_t group) {
    pos_category_done_t done = {change, rev, group, 0};
    run(POS_CATEGORY_DONE, &done, sizeof done);
}

void icashfx_category_refused(uint32_t change, uint32_t rev) {
    pos_failure_t failure;
    memset(&failure, 0, sizeof failure);
    failure.change = change;
    failure.rev = rev;
    run(POS_CATEGORY_REFUSED, &failure, sizeof failure);
}

size_t icashfx_feed(const ev_t *command) {
    hub_out_t out = hub_memlog_out(&g_pos_log);
    g_pos_log.n_facts = 0;
    if (command == NULL || hub_run(&g_pos_hub, command, &out, NULL) != HUB_OK) g_pos_log.n_facts = 0;
    return g_pos_log.n_facts;
}

const ev_t *icashfx_fact(size_t index) {
    return index < g_pos_log.n_facts ? &g_pos_facts[index] : NULL;
}
