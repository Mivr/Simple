#include <stdio.h>
#include <string.h>

#include "systems/club/pos/catalog/tests/posfx.h"

static ev_t posfx_facts[POS_MAX_EMIT];
static unsigned posfx_count;
static ev_t posfx_history[POSFX_LOG_CAP];
static unsigned posfx_history_count;
static rx_fold_desc_t posfx_folds[1];
static rx_reactor_desc_t posfx_reactors[1];

ev_t posfx_ev(uint16_t type, const void *payload, size_t bytes) {
    ev_t event;
    memset(&event, 0, sizeof event);
    if (!ev_put(&event, pos_type(type), payload, bytes)) memset(&event, 0xEE, sizeof event);
    event.h.corr = 77;
    event.h.mono_ms = 9000;
    return event;
}

unsigned posfx_react(const pos_slice_t *catalog, const ev_t *command) {
    const void *slices[1];
    rx_emit_t out;
    slices[0] = catalog;
    out.ev = posfx_facts;
    out.n = 0;
    out.cap = POS_MAX_EMIT;
    memset(posfx_facts, 0, sizeof posfx_facts);
    pos_react(slices, command, &out);
    posfx_count = out.n;
    return out.n;
}

unsigned posfx_send(pos_slice_t *catalog, const ev_t *command) {
    unsigned count = posfx_react(catalog, command), index;
    for (index = 0; index < count && index < POS_MAX_EMIT; index++) {
        pos_fold(catalog, &posfx_facts[index]);
        if (posfx_history_count < POSFX_LOG_CAP) posfx_history[posfx_history_count++] = posfx_facts[index];
    }
    return count;
}

const ev_t *posfx_fact(unsigned index) {
    return &posfx_facts[index < POS_MAX_EMIT ? index : 0];
}

uint16_t posfx_type(unsigned index) {
    return index < posfx_count ? posfx_facts[index].h.type : 0;
}

pos_rejected_t posfx_rejected(unsigned index) {
    pos_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    if (index >= posfx_count || !ev_get(&posfx_facts[index], pos_type(POS_REJECTED), &rejected, sizeof rejected)) {
        memset(&rejected, 0xFF, sizeof rejected);
    }
    return rejected;
}

uint8_t posfx_reason(unsigned index) {
    return posfx_rejected(index).reason;
}

void posfx_log_reset(void) {
    posfx_history_count = 0;
}

unsigned posfx_logged(void) {
    return posfx_history_count;
}

uint16_t posfx_logged_type(unsigned index) {
    return index < posfx_history_count ? posfx_history[index].h.type : 0;
}

void posfx_replay(pos_slice_t *fresh) {
    unsigned index;
    for (index = 0; index < posfx_history_count; index++) pos_fold(fresh, &posfx_history[index]);
}

void posfx_copy(char *field, size_t bytes, const char *text) {
    size_t length = strlen(text);
    memset(field, 0, bytes);
    memcpy(field, text, length < bytes ? length : bytes);
}

pos_put_item_t posfx_item(uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group) {
    pos_put_item_t put;
    char inv[32];
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    put.prev_pos_id = prev_pos_id;
    put.price_cents = price_cents;
    put.tax_group = POSFX_TAX;
    put.unit = POSFX_UNIT;
    put.groups[0] = group;
    put.n_groups = group == 0 ? 0 : 1;
    (void)snprintf(inv, sizeof inv, "BAR-%u", (unsigned)pos_id);
    posfx_copy(put.inv, sizeof put.inv, inv);
    return put;
}

pos_request_add_t posfx_add(const char *name, int32_t price_cents, uint32_t group) {
    pos_request_add_t add;
    memset(&add, 0, sizeof add);
    add.price_cents = price_cents;
    add.group = group;
    posfx_copy(add.name, sizeof add.name, name);
    return add;
}

static pos_request_change_t edit(uint32_t key, uint8_t mask) {
    pos_request_change_t request;
    memset(&request, 0, sizeof request);
    request.key = key;
    request.mask = mask;
    return request;
}

pos_request_change_t posfx_rename(uint32_t key, const char *name) {
    pos_request_change_t request = edit(key, POS_FIELD_NAME);
    posfx_copy(request.name, sizeof request.name, name);
    return request;
}

pos_request_change_t posfx_reprice(uint32_t key, int32_t price_cents) {
    pos_request_change_t request = edit(key, POS_FIELD_PRICE);
    request.price_cents = price_cents;
    return request;
}

pos_request_change_t posfx_regroup(uint32_t key, uint32_t group) {
    pos_request_change_t request = edit(key, POS_FIELD_GROUP);
    request.group = group;
    return request;
}

pos_request_change_t posfx_sales(uint32_t key, uint8_t forbid) {
    pos_request_change_t request = edit(key, POS_FIELD_SALES);
    request.forbid = forbid;
    return request;
}

unsigned posfx_put_item(pos_slice_t *catalog, const pos_put_item_t *put) {
    ev_t command = posfx_ev(POS_PUT_ITEM, put, sizeof *put);
    return posfx_send(catalog, &command);
}

unsigned posfx_put_name(pos_slice_t *catalog, uint32_t pos_id, const char *name) {
    pos_put_name_t put;
    ev_t command;
    memset(&put, 0, sizeof put);
    put.pos_id = pos_id;
    posfx_copy(put.name, sizeof put.name, name);
    command = posfx_ev(POS_PUT_ITEM_NAME, &put, sizeof put);
    return posfx_send(catalog, &command);
}

unsigned posfx_put_group(pos_slice_t *catalog, uint32_t group, const char *name) {
    pos_group_t put;
    ev_t command;
    memset(&put, 0, sizeof put);
    put.group = group;
    posfx_copy(put.name, sizeof put.name, name);
    command = posfx_ev(POS_PUT_GROUP, &put, sizeof put);
    return posfx_send(catalog, &command);
}

unsigned posfx_pull_complete(pos_slice_t *catalog, uint32_t last_pos_id, uint32_t count) {
    pos_pull_complete_t done = {last_pos_id, count};
    ev_t command = posfx_ev(POS_PULL_COMPLETE, &done, sizeof done);
    return posfx_send(catalog, &command);
}

unsigned posfx_request_add(pos_slice_t *catalog, const pos_request_add_t *add) {
    ev_t command = posfx_ev(POS_REQUEST_ADD, add, sizeof *add);
    return posfx_send(catalog, &command);
}

unsigned posfx_request(pos_slice_t *catalog, const pos_request_change_t *request) {
    ev_t command = posfx_ev(POS_REQUEST_CHANGE, request, sizeof *request);
    return posfx_send(catalog, &command);
}

unsigned posfx_done(pos_slice_t *catalog, uint32_t change, uint32_t rev, uint32_t pos_id) {
    pos_change_done_t done = {change, rev, pos_id, 0};
    ev_t command = posfx_ev(POS_CHANGE_DONE, &done, sizeof done);
    return posfx_send(catalog, &command);
}

unsigned posfx_refused(pos_slice_t *catalog, uint32_t change, uint32_t rev, const char *reason) {
    pos_failure_t refused;
    ev_t command;
    memset(&refused, 0, sizeof refused);
    refused.change = change;
    refused.rev = rev;
    posfx_copy(refused.reason, sizeof refused.reason, reason);
    command = posfx_ev(POS_CHANGE_REFUSED, &refused, sizeof refused);
    return posfx_send(catalog, &command);
}

void posfx_pull(pos_slice_t *catalog, uint32_t pos_id, uint32_t prev_pos_id, int32_t price_cents, uint32_t group,
                const char *name) {
    pos_put_item_t put = posfx_item(pos_id, prev_pos_id, price_cents, group);
    (void)posfx_put_item(catalog, &put);
    (void)posfx_put_name(catalog, pos_id, name);
}

void posfx_menu(pos_slice_t *catalog) {
    (void)posfx_put_group(catalog, POSFX_COCKTAILS, "Коктейли");
    (void)posfx_put_group(catalog, POSFX_HOT, "Hot drinks");
    (void)posfx_put_group(catalog, POSFX_SOFT, "Безалкохолни");
    posfx_pull(catalog, POSFX_GIN, 0, 650, POSFX_COCKTAILS, "Gin tonic");
    posfx_pull(catalog, POSFX_ESPRESSO, POSFX_GIN, 200, POSFX_HOT, "Espresso");
    posfx_pull(catalog, POSFX_LEMONADE, POSFX_ESPRESSO, 400, POSFX_SOFT, "Лимонада");
    posfx_pull(catalog, POSFX_MOJITO, POSFX_LEMONADE, 750, POSFX_COCKTAILS, "Мохито");
    (void)posfx_pull_complete(catalog, POSFX_MOJITO, 4);
}

pos_view_t posfx_view(const pos_slice_t *catalog, uint32_t key) {
    pos_view_t view;
    memset(&view, 0, sizeof view);
    if (!pos_view(catalog, key, &view)) memset(&view, 0xFF, sizeof view.key);
    return view;
}

pos_change_info_t posfx_change(const pos_slice_t *catalog, uint32_t key) {
    pos_change_info_t info;
    memset(&info, 0, sizeof info);
    (void)pos_change_of(catalog, key, &info);
    return info;
}

uint32_t posfx_key(const pos_slice_t *catalog, uint32_t pos_id) {
    return pos_key_of_pos_id(catalog, pos_id);
}

uint8_t posfx_sale(const pos_slice_t *catalog, uint32_t key) {
    return posfx_view(catalog, key).sale;
}

uint8_t posfx_sync(const pos_slice_t *catalog, uint32_t key) {
    return posfx_view(catalog, key).sync;
}

uint8_t posfx_last(const pos_slice_t *catalog, uint32_t key) {
    return posfx_view(catalog, key).last;
}

uint8_t posfx_flags(const pos_slice_t *catalog, uint32_t key) {
    return posfx_view(catalog, key).flags;
}

int32_t posfx_price(const pos_slice_t *catalog, uint32_t key) {
    return posfx_view(catalog, key).price_cents;
}

bool posfx_named(const pos_slice_t *catalog, uint32_t key, const char *name) {
    return posfx_is(posfx_view(catalog, key).name, name);
}

bool posfx_inv_is(const pos_slice_t *catalog, uint32_t key, const char *inv) {
    return posfx_is(posfx_view(catalog, key).inv, inv);
}

uint8_t posfx_change_kind(const pos_slice_t *catalog, uint32_t key) {
    return posfx_change(catalog, key).kind;
}

uint8_t posfx_change_state(const pos_slice_t *catalog, uint32_t key) {
    return posfx_change(catalog, key).state;
}

uint32_t posfx_change_rev(const pos_slice_t *catalog, uint32_t key) {
    return posfx_change(catalog, key).rev;
}

uint8_t posfx_change_mask(const pos_slice_t *catalog, uint32_t key) {
    return posfx_change(catalog, key).mask;
}

uint32_t posfx_change_pos_id(const pos_slice_t *catalog, uint32_t key) {
    return posfx_change(catalog, key).pos_id;
}

bool posfx_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

rx_wiring_t posfx_wiring(void) {
    const club_fold_t *fold = &catalog_module.folds[0];
    const club_reactor_t *reactor = &catalog_module.reactors[0];
    rx_wiring_t wiring;
    posfx_folds[0] = (rx_fold_desc_t){fold->slice, fold->in, fold->n_in, fold->fn, fold->name};
    posfx_reactors[0] = (rx_reactor_desc_t){reactor->in,    reactor->n_in,     reactor->reads, reactor->n_reads,
                                            reactor->emits, reactor->n_emits,  reactor->max_emit,
                                            reactor->rank,  reactor->fn,       reactor->name};
    wiring = (rx_wiring_t){catalog_module.types, catalog_module.n_types, posfx_folds, 1, posfx_reactors, 1,
                           CLUB_SLICE_POS + 1};
    return wiring;
}
