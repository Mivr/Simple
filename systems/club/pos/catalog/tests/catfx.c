#include <string.h>

#include "systems/club/pos/catalog/tests/catfx.h"

pos_put_category_t catfx_listing(uint32_t group, uint32_t prev_group, int32_t order) {
    pos_put_category_t put;
    memset(&put, 0, sizeof put);
    put.group = group;
    put.prev_group = prev_group;
    put.order = order;
    return put;
}

unsigned catfx_put_name(pos_slice_t *catalog, uint32_t group, const char *name) {
    pos_group_t put;
    ev_t command;
    memset(&put, 0, sizeof put);
    put.group = group;
    posfx_copy(put.name, sizeof put.name, name);
    command = posfx_ev(POS_PUT_CATEGORY_NAME, &put, sizeof put);
    return posfx_send(catalog, &command);
}

unsigned catfx_put_category(pos_slice_t *catalog, const pos_put_category_t *put) {
    ev_t command = posfx_ev(POS_PUT_CATEGORY, put, sizeof *put);
    return posfx_send(catalog, &command);
}

unsigned catfx_list_row(pos_slice_t *catalog, uint32_t group, uint32_t prev_group, int32_t order, const char *name) {
    pos_put_category_t put = catfx_listing(group, prev_group, order);
    unsigned count = catfx_put_name(catalog, group, name);
    return count + catfx_put_category(catalog, &put);
}

unsigned catfx_complete(pos_slice_t *catalog, uint32_t last_group, uint32_t count) {
    pos_categories_complete_t done = {last_group, count};
    ev_t command = posfx_ev(POS_CATEGORIES_COMPLETE, &done, sizeof done);
    return posfx_send(catalog, &command);
}

unsigned catfx_list_menu(pos_slice_t *catalog) {
    unsigned count = catfx_list_row(catalog, POSFX_COCKTAILS, 0, CATFX_ORDER_COCKTAILS, "Коктейли");
    count += catfx_list_row(catalog, POSFX_HOT, POSFX_COCKTAILS, CATFX_ORDER_HOT, "Hot drinks");
    count += catfx_list_row(catalog, POSFX_SOFT, POSFX_HOT, CATFX_ORDER_SOFT, "Безалкохолни");
    return count + catfx_complete(catalog, POSFX_SOFT, 3);
}

void catfx_listed_menu(pos_slice_t *catalog) {
    memset(catalog, 0, sizeof *catalog);
    posfx_log_reset();
    posfx_menu(catalog);
    (void)catfx_list_menu(catalog);
}

pos_request_category_add_t catfx_add_request(const char *name, uint8_t mask, uint16_t order) {
    pos_request_category_add_t add;
    memset(&add, 0, sizeof add);
    add.mask = mask;
    add.order = order;
    posfx_copy(add.name, sizeof add.name, name);
    return add;
}

static unsigned send_add(pos_slice_t *catalog, const pos_request_category_add_t *add) {
    ev_t command = posfx_ev(POS_REQUEST_CATEGORY_ADD, add, sizeof *add);
    return posfx_send(catalog, &command);
}

unsigned catfx_add(pos_slice_t *catalog, const char *name) {
    pos_request_category_add_t add = catfx_add_request(name, POS_CATEGORY_FIELD_NAME, 0);
    return send_add(catalog, &add);
}

unsigned catfx_add_ordered(pos_slice_t *catalog, const char *name, uint16_t order) {
    pos_request_category_add_t add = catfx_add_request(name, POS_CATEGORY_FIELDS_ALL, order);
    return send_add(catalog, &add);
}

pos_request_category_change_t catfx_rename(uint32_t group, const char *name) {
    pos_request_category_change_t request;
    memset(&request, 0, sizeof request);
    request.group = group;
    request.mask = POS_CATEGORY_FIELD_NAME;
    posfx_copy(request.name, sizeof request.name, name);
    return request;
}

pos_request_category_change_t catfx_reorder(uint32_t group, uint16_t order) {
    pos_request_category_change_t request;
    memset(&request, 0, sizeof request);
    request.group = group;
    request.mask = POS_CATEGORY_FIELD_ORDER;
    request.order = order;
    return request;
}

unsigned catfx_change(pos_slice_t *catalog, const pos_request_category_change_t *request) {
    ev_t command = posfx_ev(POS_REQUEST_CATEGORY_CHANGE, request, sizeof *request);
    return posfx_send(catalog, &command);
}

unsigned catfx_discard(pos_slice_t *catalog, uint32_t group) {
    pos_group_id_t discard = {group, 0};
    ev_t command = posfx_ev(POS_REQUEST_CATEGORY_DISCARD, &discard, sizeof discard);
    return posfx_send(catalog, &command);
}

unsigned catfx_done(pos_slice_t *catalog, uint32_t change, uint32_t rev, uint32_t group) {
    pos_category_done_t done = {change, rev, group, 0};
    ev_t command = posfx_ev(POS_CATEGORY_DONE, &done, sizeof done);
    return posfx_send(catalog, &command);
}

unsigned catfx_refused(pos_slice_t *catalog, uint32_t change, uint32_t rev, const char *reason) {
    pos_failure_t refused;
    ev_t command;
    memset(&refused, 0, sizeof refused);
    refused.change = change;
    refused.rev = rev;
    posfx_copy(refused.reason, sizeof refused.reason, reason);
    command = posfx_ev(POS_CATEGORY_REFUSED, &refused, sizeof refused);
    return posfx_send(catalog, &command);
}

static void fact_payload(unsigned index, uint16_t type, void *payload, size_t bytes) {
    memset(payload, 0, bytes);
    if (posfx_type(index) != type || !ev_get(posfx_fact(index), pos_type(type), payload, bytes)) {
        memset(payload, 0xEE, bytes);
    }
}

pos_category_change_set_t catfx_change_set_fact(unsigned index) {
    pos_category_change_set_t set;
    fact_payload(index, POS_CATEGORY_CHANGE_SET, &set, sizeof set);
    return set;
}

pos_category_applied_t catfx_applied_fact(unsigned index) {
    pos_category_applied_t applied;
    fact_payload(index, POS_CATEGORY_APPLIED, &applied, sizeof applied);
    return applied;
}

pos_category_set_t catfx_set_fact(unsigned index) {
    pos_category_set_t set;
    fact_payload(index, POS_CATEGORY_SET, &set, sizeof set);
    return set;
}

pos_failure_t catfx_failed_fact(unsigned index) {
    pos_failure_t failed;
    fact_payload(index, POS_CATEGORY_FAILED, &failed, sizeof failed);
    return failed;
}

uint32_t catfx_group_fact(unsigned index, uint16_t type) {
    pos_group_id_t fact;
    fact_payload(index, type, &fact, sizeof fact);
    return fact.group;
}

pos_group_t catfx_group_set_fact(unsigned index) {
    pos_group_t set;
    fact_payload(index, POS_GROUP_SET, &set, sizeof set);
    return set;
}

pos_category_info_t catfx_info(const pos_slice_t *catalog, uint32_t group) {
    pos_category_info_t info;
    memset(&info, 0, sizeof info);
    if (!pos_category(catalog, group, &info)) memset(&info, 0xFF, sizeof info.group);
    return info;
}

int32_t catfx_order(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).order;
}

uint8_t catfx_kind(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).kind;
}

uint32_t catfx_rev(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).rev;
}

uint8_t catfx_flags(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).flags;
}

uint8_t catfx_state(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).state;
}

uint8_t catfx_name_flags(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).name_flags;
}

bool catfx_order_known(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).order_known;
}

bool catfx_pushable(const pos_slice_t *catalog, uint32_t change) {
    return catfx_push(catalog, change).pushable;
}

uint8_t catfx_sync(const pos_slice_t *catalog, uint32_t group) {
    return catfx_info(catalog, group).sync;
}

bool catfx_failed_is(unsigned index, uint32_t change, const char *reason) {
    pos_failure_t failed = catfx_failed_fact(index);
    return failed.change == change && strncmp(failed.reason, reason, sizeof failed.reason) == 0 &&
           strlen(reason) <= sizeof failed.reason;
}

bool catfx_named(const pos_slice_t *catalog, uint32_t group, const char *name) {
    pos_category_info_t info;
    if (!pos_category(catalog, group, &info)) return false;
    return posfx_is(info.name, name);
}

pos_category_push_t catfx_push(const pos_slice_t *catalog, uint32_t change) {
    pos_category_push_t push;
    memset(&push, 0, sizeof push);
    if (!pos_category_push(catalog, change, &push)) memset(&push, 0xFF, sizeof push.change);
    return push;
}

const pos_category_t *catfx_entry(const pos_slice_t *catalog, uint32_t group) {
    uint32_t slot;
    for (slot = 0; slot < POS_GROUPS_CAP; slot++) {
        if (group != 0 && catalog->groups[slot].group == group) return &catalog->categories.entries[slot];
    }
    return &catalog->categories.entries[0];
}
