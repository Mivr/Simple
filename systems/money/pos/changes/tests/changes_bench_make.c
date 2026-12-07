#include <string.h>

#include "systems/money/pos/changes/tests/changes_bench.h"
#include "systems/money/pos/changes/tests/changes_direct.h"

static direct_sink raw_sink;

static unsigned send_facts(uint16_t kind, const void *payload, uint32_t bytes) {
    if (bench_step(kind, payload, bytes) != EVTEST_OK) return UINT32_MAX;
    return bench_facts();
}

pos_request_add changes_bench_add(const char *name, int32_t price_cents, uint32_t group) {
    pos_request_add add = {.call = changes_bench_call(POS_TOOL_ADD_PRODUCT), .price_cents = price_cents, .group = group};
    changes_bench_copy(add.name, sizeof add.name, name);
    return add;
}

static pos_request_change edit(uint32_t key, uint8_t mask) {
    pos_request_change request = {.call = changes_bench_call(POS_TOOL_UPDATE_PRODUCT), .key = key, .mask = mask};
    return request;
}

pos_request_change bench_rename(uint32_t key, const char *name) {
    pos_request_change request = edit(key, POS_FIELD_NAME);
    changes_bench_copy(request.name, sizeof request.name, name);
    return request;
}

pos_request_change bench_reprice(uint32_t key, int32_t price_cents) {
    pos_request_change request = edit(key, POS_FIELD_PRICE);
    request.price_cents = price_cents;
    return request;
}

pos_request_change bench_regroup(uint32_t key, uint32_t group) {
    pos_request_change request = edit(key, POS_FIELD_GROUP);
    request.group = group;
    return request;
}

pos_request_change changes_bench_sales(uint32_t key, uint8_t forbid) {
    pos_request_change request = edit(key, POS_FIELD_SALES);
    request.forbid = forbid;
    return request;
}

unsigned bench_request_add(const pos_request_add *add) {
    return send_facts(POS_REQUEST_ADD, add, sizeof *add);
}

unsigned bench_request(const pos_request_change *request) {
    return send_facts(POS_REQUEST_CHANGE, request, sizeof *request);
}

uint32_t changes_bench_done(uint32_t change, uint32_t rev, uint32_t pos_id) {
    pos_change_done done = {.change = change, .rev = rev, .pos_id = pos_id};
    return send_facts(POS_CHANGE_DONE, &done, sizeof done);
}

uint32_t changes_bench_refused(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure refused = {.change = change, .rev = rev};
    changes_bench_copy(refused.reason, sizeof refused.reason, reason);
    return send_facts(POS_CHANGE_REFUSED, &refused, sizeof refused);
}

pos_put_category bench_listing(uint32_t group, uint32_t prev_group, int32_t order) {
    pos_put_category put = {.group = group, .prev_group = prev_group, .order = order};
    return put;
}

pos_request_category_add bench_category_add_request(const char *name, uint8_t mask, uint16_t order) {
    pos_request_category_add add = {.call = changes_bench_call(POS_TOOL_ADD_CATEGORY), .mask = mask, .order = order};
    changes_bench_copy(add.name, sizeof add.name, name);
    return add;
}

pos_request_category_change bench_category_rename(uint32_t group, const char *name) {
    pos_request_category_change request = {.call = changes_bench_call(POS_TOOL_UPDATE_CATEGORY), .group = group,
                                           .mask = POS_CATEGORY_FIELD_NAME};
    changes_bench_copy(request.name, sizeof request.name, name);
    return request;
}

pos_request_category_change bench_category_reorder(uint32_t group, uint16_t order) {
    pos_request_category_change request = {.call = changes_bench_call(POS_TOOL_UPDATE_CATEGORY), .group = group,
                                           .mask = POS_CATEGORY_FIELD_ORDER, .order = order};
    return request;
}

unsigned bench_put_category_name(uint32_t group, const char *name) {
    pos_group put = {.group = group};
    changes_bench_copy(put.name, sizeof put.name, name);
    return send_facts(POS_PUT_CATEGORY_NAME, &put, sizeof put);
}

uint32_t changes_bench_put_category(const pos_put_category *put) {
    return send_facts(POS_PUT_CATEGORY, put, sizeof *put);
}

unsigned bench_list_row(uint32_t group, uint32_t prev_group, int32_t order, const char *name) {
    pos_put_category put = bench_listing(group, prev_group, order);
    unsigned count = bench_put_category_name(group, name);
    return count + changes_bench_put_category(&put);
}

unsigned bench_complete(uint32_t last_group, uint32_t count) {
    pos_categories_complete done = {.last_group = last_group, .count = count};
    return send_facts(POS_CATEGORIES_COMPLETE, &done, sizeof done);
}

unsigned bench_list_count(void) {
    unsigned count = bench_list_row(BENCH_COCKTAILS, 0, BENCH_ORDER_COCKTAILS, "Коктейли");
    count += bench_list_row(BENCH_HOT, BENCH_COCKTAILS, BENCH_ORDER_HOT, "Hot drinks");
    count += bench_list_row(BENCH_SOFT, BENCH_HOT, BENCH_ORDER_SOFT, "Безалкохолни");
    return count + bench_complete(BENCH_SOFT, 3);
}

bool bench_list_menu(void) {
    return bench_list_count() < UINT32_MAX / 2u;
}

bool bench_open_listed(void) {
    return bench_open_menu() && bench_list_menu();
}

unsigned bench_category_add(const char *name) {
    pos_request_category_add add = bench_category_add_request(name, POS_CATEGORY_FIELD_NAME, 0);
    return send_facts(POS_REQUEST_CATEGORY_ADD, &add, sizeof add);
}

unsigned bench_category_add_ordered(const char *name, uint16_t order) {
    pos_request_category_add add = bench_category_add_request(name, POS_CATEGORY_FIELDS_ALL, order);
    return send_facts(POS_REQUEST_CATEGORY_ADD, &add, sizeof add);
}

unsigned bench_category_change(const pos_request_category_change *request) {
    return send_facts(POS_REQUEST_CATEGORY_CHANGE, request, sizeof *request);
}

unsigned bench_category_discard(uint32_t group) {
    pos_request_category_discard discard = {.call = changes_bench_call(POS_TOOL_REMOVE_CATEGORY), .group = group};
    return send_facts(POS_REQUEST_CATEGORY_DISCARD, &discard, sizeof discard);
}

unsigned bench_category_done(uint32_t change, uint32_t rev, uint32_t group) {
    pos_category_done done = {.change = change, .rev = rev, .group = group};
    return send_facts(POS_CATEGORY_DONE, &done, sizeof done);
}

unsigned bench_category_refused(uint32_t change, uint32_t rev, const char *reason) {
    pos_failure refused = {.change = change, .rev = rev};
    changes_bench_copy(refused.reason, sizeof refused.reason, reason);
    return send_facts(POS_CATEGORY_REFUSED, &refused, sizeof refused);
}

unsigned bench_raw(uint16_t kind, const void *payload, uint32_t bytes) {
    direct_call call = {.kind = kind, .payload = payload, .payload_bytes = bytes, .menu = bench_menu()};
    changes_direct_run(&call, &raw_sink);
    return raw_sink.commits;
}

pos_rejected bench_raw_rejected(uint32_t index) {
    return direct_rejected(&raw_sink, index);
}

uint16_t bench_raw_kind(uint32_t index) {
    return direct_kind(&raw_sink, index);
}
