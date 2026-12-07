#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evcat/evcat.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_bench.h"
#include "systems/money/pos/pos_ask/tests/pos_ask_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, RAW_CAP = 700, STORED_MAX = 12, PAYLOAD_CAP = 256 };

static const char internal_failure[] = "the catalog is not available";

static const uint16_t fact_kinds[] = {POS_ITEM_SET,       POS_ITEM_NAMED,       POS_ITEM_GONE,
                                      POS_ITEM_DROPPED,   POS_GROUP_SET,        POS_GROUP_DROPPED,
                                      POS_CHANGE_SET,     POS_CHANGE_NAMED,     POS_CHANGE_APPLIED,
                                      POS_CHANGE_FAILED,  POS_REJECTED,         POS_CATEGORY_SET,
                                      POS_CATEGORY_GONE,  POS_CATEGORY_CHANGE_SET, POS_CATEGORY_APPLIED,
                                      POS_CATEGORY_FAILED, POS_CATEGORY_DROPPED};

typedef struct delivered {
    uint32_t count;
    uint16_t kind;
    uint16_t reserved;
    const unsigned char *payload;
    uint32_t bytes;
    uint32_t spare;
} delivered;

typedef struct sending {
    const unsigned char *tail;
    uint32_t tail_bytes;
    bool through_kit;
    uint8_t reserved[3];
} sending;

static char json[MODEL_JSON_CAP];
static ask_bench_book direct_book;
static items_menu base;
static items_menu work;
static model_expect want;
static bool seeded;

static void require(bool holds) {
    if (!holds) abort();
}

static uint64_t next_random(uint64_t *state) {
    uint64_t mixed = (*state += 0x9E3779B97F4A7C15u);
    mixed = (mixed ^ (mixed >> 30)) * 0xBF58476D1CE4E5B9u;
    mixed = (mixed ^ (mixed >> 27)) * 0x94D049BB133111EBu;
    return mixed ^ (mixed >> 31);
}

static uint32_t extreme_id(uint64_t *state) {
    static const uint32_t ids[] = {0,  1,  2,  3,  5,  6,  7,  9,  12, 15, 17, 18, 22, 31, 40, 44,
                                   99, 0x80000000u, 0x80000001u, 0x80000002u, 0xFFFFFFFEu, 0xFFFFFFFFu};
    uint64_t choice = next_random(state);
    if (choice % 5u == 0u) return (uint32_t)(choice >> 8);
    return ids[(choice >> 3) % (sizeof ids / sizeof ids[0])];
}

static void put_word(unsigned char *payload, uint32_t offset, uint32_t value) {
    memcpy(payload + offset, &value, sizeof value);
}

static void put_name(unsigned char *payload, uint32_t offset, uint64_t *state) {
    const char *name = model_group_names[next_random(state) % MODEL_NAMES];
    memset(payload + offset, 0, POS_NAME_BYTES);
    memcpy(payload + offset, name, strlen(name));
}

static uint32_t name_offset(uint16_t kind) {
    if (kind == POS_GROUP_SET || kind == POS_ITEM_NAMED || kind == POS_CHANGE_NAMED) return 8;
    return kind == POS_CATEGORY_CHANGE_SET ? 16u : 0u;
}

static void fill_record(uint16_t kind, unsigned char *payload, uint32_t bytes, uint64_t *state) {
    memset(payload, 0, bytes);
    for (uint32_t offset = 0; offset + 4u <= bytes && offset < 32u; offset += 4u) {
        if (next_random(state) % 3u != 0u) put_word(payload, offset, extreme_id(state));
    }
    for (uint32_t offset = 0; offset < bytes; offset++) {
        if (next_random(state) % 16u == 0u) payload[offset] = (uint8_t)next_random(state);
    }
    if (name_offset(kind) != 0u && next_random(state) % 2u == 0u) put_name(payload, name_offset(kind), state);
}

static void local_add(unsigned char *payload, uint64_t *state) {
    pos_category_change_set set = {.change = 1u + (uint32_t)(next_random(state) % 4u), .rev = 1,
                                   .group = POS_GROUP_LOCAL + 1u + (uint32_t)(next_random(state) % 3u),
                                   .kind = POS_CHANGE_ADD, .mask = POS_CATEGORY_FIELD_NAME};
    memcpy(payload, &set, sizeof set);
    put_name(payload, name_offset(POS_CATEGORY_CHANGE_SET), state);
}

static void fold_stored(uint64_t *state) {
    static _Alignas(8) unsigned char payload[PAYLOAD_CAP];
    uint16_t kind = fact_kinds[next_random(state) % (sizeof fact_kinds / sizeof fact_kinds[0])];
    const ev_entry *entry = evcat_entry(&pos_catalog, kind);
    const ev_selector *selector = &items_module.selectors[0];
    ev_head head = {.kind = kind, .seq = 1, .time_us = 1};
    require(entry != NULL && entry->fixed_bytes <= sizeof payload);
    fill_record(kind, payload, entry->fixed_bytes, state);
    if (kind == POS_CATEGORY_CHANGE_SET && next_random(state) % 2u == 0u) local_add(payload, state);
    if (evcat_layout(entry, payload, entry->fixed_bytes) != EVCAT_VALID) return;
    head.len = entry->fixed_bytes;
    for (uint16_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) selector->folds[index].fold(&work, &head, payload);
    }
}

static void prepare(const uint8_t *data) {
    uint64_t state = 0;
    uint8_t stored = (uint8_t)(data[15] % (STORED_MAX + 1u));
    if (!seeded) {
        require(pos_ask_bench_reset() && ask_bench_menu_of_old_fixture());
        memcpy(&base, ask_bench_menu(), sizeof base);
        seeded = true;
    }
    memcpy(&state, data + 24, sizeof state);
    memcpy(&work, &base, sizeof work);
    for (uint8_t record = 0; record < stored; record++) fold_stored(&state);
}

static bool through_kit(const call_request *call, const sending *send, delivered *seen) {
    require(pos_ask_bench_reset());
    require(evtest_kit_preset(pos_ask_bench_kit(), "pos.menu", &work, sizeof work) == EVTEST_OK);
    if (pos_ask_bench_send(call, send->tail, send->tail_bytes, false) != EVTEST_OK) return false;
    seen->count = pos_ask_bench_outputs();
    seen->kind = pos_ask_bench_output_kind(0);
    if (seen->count > 0u) require(pos_ask_bench_output_payload(0, &seen->payload, &seen->bytes));
    return true;
}

static void directly(const call_request *call, const sending *send, delivered *seen) {
    ask_bench_scene scene = {.tail = send->tail, .tail_bytes = send->tail_bytes,
                             .scratch_bytes = sizeof(pos_ask_scratch), .menu = &work};
    direct_book.without_state = false;
    pos_ask_bench_direct(&scene, call, &direct_book);
    require(direct_book.commits == direct_book.reserves);
    seen->count = direct_book.commits;
    seen->kind = direct_book.reserved_kind;
    seen->payload = direct_book.bytes;
    seen->bytes = direct_book.reserved_bytes;
}

static bool deliver(const call_request *call, const sending *send, delivered *seen) {
    memset(seen, 0, sizeof *seen);
    if (send->through_kit) return through_kit(call, send, seen);
    directly(call, send, seen);
    return true;
}

static void check_record(const delivered *seen) {
    const ev_entry *entry = evcat_entry(&pos_catalog, seen->kind);
    require(seen->count == 1u && entry != NULL);
    require(evcat_layout(entry, seen->payload, seen->bytes) == EVCAT_VALID);
    require(evcat_values(entry, seen->payload, seen->bytes) == EVCAT_VALID);
}

static void check_broken(const delivered *seen);

static void run_mismatched(const call_request *prefix, const sending *send) {
    call_request call = *prefix;
    delivered seen;
    call.args_bytes = send->tail_bytes == 0u ? 1u : send->tail_bytes - 1u;
    require(deliver(&call, send, &seen));
    check_record(&seen);
    require(memcmp(seen.payload, &call, sizeof call) == 0);
    check_broken(&seen);
}

static void run_structured(const uint8_t *data, bool kit) {
    model_call call;
    call_request prefix;
    delivered seen;
    sending send = {.tail = (const unsigned char *)json, .through_kit = kit};
    pos_ask_model_choose(&call, data[1], data + 2);
    send.tail_bytes = pos_ask_model_json(&call, json, sizeof json);
    prefix = pos_ask_bench_call(call.tool, send.tail_bytes);
    if (!kit && (data[0] & 6u) == 6u) {
        run_mismatched(&prefix, &send);
        return;
    }
    require(deliver(&prefix, &send, &seen));
    check_record(&seen);
    pos_ask_model_expect_of(&call, &prefix, &work, &want);
    require(seen.kind == want.kind && seen.bytes == want.bytes && memcmp(seen.payload, want.payload, want.bytes) == 0);
}

static bool envelope_holds(const call_request *call) {
    if (call->ticket.tool > CALL_TOOL_MAX || call->ticket.reserved != 0u || call->args_bytes > CALL_ARGS_MAX) return false;
    if (call->ticket.caller < CALL_CALLER_PERSON || call->ticket.caller > CALL_CALLER_LOGGED) return false;
    return call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX;
}

static void check_broken(const delivered *seen) {
    uint32_t fixed = seen->kind == POS_ANSWERED_PRODUCTS ? sizeof(pos_answered_products) : sizeof(pos_answered_categories);
    require(seen->kind == POS_ANSWERED_PRODUCTS || seen->kind == POS_ANSWERED_CATEGORIES);
    require(seen->bytes == fixed + sizeof internal_failure - 1u);
    require(memcmp(seen->payload + fixed, internal_failure, sizeof internal_failure - 1u) == 0);
}

static void run_raw(const uint8_t *data, size_t size, bool kit) {
    delivered seen;
    sending send = {.tail = data + HEADER_BYTES, .through_kit = kit};
    call_request call;
    send.tail_bytes = (uint32_t)(size - HEADER_BYTES < RAW_CAP ? size - HEADER_BYTES : RAW_CAP);
    call = pos_ask_bench_call((uint16_t)(data[1] % (POS_TOOLS + 1u)), send.tail_bytes);
    if ((data[0] & 4u) != 0u) memcpy(&call, data + 16, 16);
    if ((data[0] & 8u) != 0u) call.args_bytes = (uint32_t)(data[2] | (data[3] << 8));
    if ((data[0] & 0x48u) == 0x48u) call.args_bytes = CALL_ARGS_MAX - 1u + data[2] % 3u;
    if (!deliver(&call, &send, &seen)) return;
    if (!envelope_holds(&call)) {
        require(seen.count == 0u);
        return;
    }
    check_record(&seen);
    require(memcmp(seen.payload, &call, sizeof call) == 0);
    if (call.ticket.tool >= POS_TOOLS || call.args_bytes != send.tail_bytes) check_broken(&seen);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    bool kit = (data[0] & 0xF0u) == 0x50u;
    prepare(data);
    if ((data[0] & 1u) != 0u) run_structured(data, kit);
    else run_raw(data, size, kit);
    return 0;
}
