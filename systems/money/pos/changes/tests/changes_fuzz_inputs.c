#include <string.h>

#include "systems/money/pos/changes/tests/changes_fuzz.h"

static const int32_t prices[] = {-1, 0, 1, 200, 650, 100000, 100001, INT32_MAX};

static void put(unsigned char *payload, const void *value, size_t bytes) {
    memcpy(payload, value, bytes);
}

static call_request call_of(uint16_t tool, uint8_t wild) {
    call_request call = {.ticket = {.conn = 9, .person = 2, .tool = tool, .caller = CALL_CALLER_PERSON}, .starts = 3,
                         .address = {.system = BENCH_SYSTEM, .slot = BENCH_SLOT}};
    if (wild % 32u == 1u) call.ticket.tool = CALL_TOOL_MAX + 1u;
    if (wild % 32u == 2u) call.ticket.caller = 0;
    if (wild % 32u == 3u) call.address.slot = CALL_SLOT_MAX + 1u;
    return call;
}

static void make_add(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_request_add add = {.call = call_of(POS_TOOL_ADD_PRODUCT, record[1]), .price_cents = prices[record[2] % 8u],
                           .group = changes_fuzz_id(record[3]), .tax_group = record[4] % 3u == 0 ? 0u : record[4] % 4u + 1u,
                           .unit = record[5] % 3u == 0 ? 0u : record[5] % 3u};
    fuzz_name(add.name, sizeof add.name, record[6], false);
    input->bytes = sizeof add;
    put(payload, &add, sizeof add);
}

static void tidy_change(pos_request_change *request) {
    request->mask = (uint8_t)(request->mask & 15u);
    if ((request->mask & POS_FIELD_NAME) == 0) memset(request->name, 0, sizeof request->name);
    if ((request->mask & POS_FIELD_PRICE) == 0) request->price_cents = 0;
    if ((request->mask & POS_FIELD_GROUP) == 0) request->group = 0;
    if ((request->mask & POS_FIELD_SALES) == 0) request->forbid = 0;
    if (request->forbid > 1) request->forbid = 1;
    if ((request->mask & POS_FIELD_GROUP) != 0) request->group = (uint32_t[]){5, 7, 9, 12, 99}[request->key % 5u];
}

static void make_change(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_request_change request = {.call = call_of(POS_TOOL_UPDATE_PRODUCT, record[1]),
                                  .key = record[2] % 4u == 0 ? changes_fuzz_id(record[2]) : 1u + record[2] % 6u,
                                  .price_cents = prices[record[3] % 8u], .group = changes_fuzz_id(record[4]),
                                  .mask = (uint8_t)(record[5] % 17u), .forbid = record[6] % 3u};
    fuzz_name(request.name, sizeof request.name, record[7], false);
    if (record[8] % 16u != 0) tidy_change(&request);
    input->bytes = sizeof request;
    put(payload, &request, sizeof request);
}

static void make_category_add(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    static const uint32_t orders[] = {0, 1, 12, 9999, 10000, 65535};
    pos_request_category_add add = {.call = call_of(POS_TOOL_ADD_CATEGORY, record[1]), .order = orders[record[2] % 6u],
                                    .mask = (uint8_t)(record[3] % 5u)};
    fuzz_name(add.name, sizeof add.name, record[4], false);
    if (record[5] % 16u != 0) {
        add.mask = (uint8_t)(1u + record[3] % 3u);
        if ((add.mask & POS_CATEGORY_FIELD_ORDER) == 0) add.order = 0;
    }
    input->bytes = sizeof add;
    put(payload, &add, sizeof add);
}

static void make_category_change(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    static const uint16_t orders[] = {0, 1, 4, 9999, 10000, 65535};
    pos_request_category_change request = {.call = call_of(POS_TOOL_UPDATE_CATEGORY, record[1]),
                                           .group = record[2] % 4u == 0 ? changes_fuzz_id(record[2]) : (uint32_t[]){5, 7, 9, 0x80000001u}[record[2] % 4u],
                                           .order = orders[record[3] % 6u], .mask = (uint8_t)(record[4] % 5u)};
    fuzz_name(request.name, sizeof request.name, record[5], false);
    if (record[6] % 16u != 0) {
        request.mask = (uint8_t)(1u + record[4] % 3u);
        if ((request.mask & POS_CATEGORY_FIELD_NAME) == 0) memset(request.name, 0, sizeof request.name);
        if ((request.mask & POS_CATEGORY_FIELD_ORDER) == 0) request.order = 0;
    }
    input->bytes = sizeof request;
    put(payload, &request, sizeof request);
}

static void make_discard(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_request_category_discard discard = {.call = call_of(POS_TOOL_REMOVE_CATEGORY, record[1]), .group = changes_fuzz_id(record[2])};
    input->bytes = sizeof discard;
    put(payload, &discard, sizeof discard);
}

static void make_done(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_change_done done = {.change = changes_fuzz_id(record[1]) % 8u, .rev = changes_fuzz_id(record[2]) % 5u, .pos_id = changes_fuzz_id(record[3]),
                            .reserved = record[4] % 16u == 0 ? 1u : 0u};
    pos_category_done category = {.change = done.change, .rev = done.rev, .group = changes_fuzz_id(record[3]), .reserved = done.reserved};
    input->bytes = sizeof done;
    put(payload, input->kind == POS_CHANGE_DONE ? (const void *)&done : (const void *)&category, sizeof done);
}

static void make_refused(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_failure refused = {.change = changes_fuzz_id(record[1]) % 8u, .rev = changes_fuzz_id(record[2]) % 5u};
    fuzz_name(refused.reason, sizeof refused.reason, record[3], false);
    input->bytes = sizeof refused;
    put(payload, &refused, sizeof refused);
}

static void make_name(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_group put_name = {.group = changes_fuzz_id(record[1]), .flags = (uint8_t)(record[2] % 3u == 0 ? 1u : 0u),
                          .reserved = {0, 0, (uint8_t)(record[3] % 32u == 0 ? 1u : 0u)}};
    fuzz_name(put_name.name, sizeof put_name.name, record[4], false);
    input->bytes = sizeof put_name;
    put(payload, &put_name, sizeof put_name);
}

static void make_listing(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_put_category listing = {.group = changes_fuzz_id(record[1]), .prev_group = changes_fuzz_id(record[2]), .order = (int32_t)(record[3] % 14u) - 2,
                                .stand = record[4] % 3u == 0 ? 0u : changes_fuzz_id(record[5]) % 5u, .flags = (uint8_t)(record[6] % 13u)};
    fuzz_name(listing.stand_name, sizeof listing.stand_name, record[7], false);
    if (record[8] % 4u != 0) memset(listing.stand_name, 0, sizeof listing.stand_name);
    input->bytes = sizeof listing;
    put(payload, &listing, sizeof listing);
}

static void make_complete(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    pos_categories_complete done = {.last_group = changes_fuzz_id(record[1]), .count = record[2] % 3u};
    input->bytes = sizeof done;
    put(payload, &done, sizeof done);
}

static const uint16_t kinds[] = {POS_REQUEST_ADD, POS_REQUEST_CHANGE, POS_REQUEST_CATEGORY_ADD, POS_REQUEST_CATEGORY_CHANGE,
                                 POS_REQUEST_CATEGORY_DISCARD, POS_CHANGE_DONE, POS_CHANGE_REFUSED, POS_CATEGORY_DONE,
                                 POS_CATEGORY_REFUSED, POS_PUT_CATEGORY_NAME, POS_PUT_CATEGORY, POS_CATEGORIES_COMPLETE};

typedef void (*fuzz_builder)(const uint8_t *record, unsigned char *payload, fuzz_input *input);

static const fuzz_builder builders[] = {make_add,  make_change,  make_category_add, make_category_change, make_discard, make_done,
                                        make_refused, make_done, make_refused,      make_name,            make_listing, make_complete};

bool fuzz_delivered(const uint8_t *record, unsigned char *payload, fuzz_input *input) {
    unsigned choice = record[0] % (sizeof kinds / sizeof kinds[0]);
    input->kind = kinds[choice];
    memset(payload, 0, FUZZ_PAYLOAD_BYTES);
    builders[choice](record, payload, input);
    return true;
}
