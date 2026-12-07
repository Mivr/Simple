#include "lib/rt/evstep/tests/relay.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/src/evstep_internal.h"

enum { WORD_BYTES = 8, PREFIX_BYTES = 64, FLIP_BIT = 0x01, HOLD_FIXED = sizeof(hold_out), ORDER_FIXED = sizeof(relay_order) };

static relay_kit the_relay;
static hold_tally hold_state;
static uint64_t send_state;

relay_seen relay_last;
const int64_t relay_time = 1767225600654321;
const uint32_t relay_origin_crc = 0xC0DEF00Du;

static const ev_field order_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(relay_order, value), .count = 1},
    {.name = "act", .scalar = EV_U16, .offset = offsetof(relay_order, act), .count = 1},
    {.name = "outs", .scalar = EV_U16, .offset = offsetof(relay_order, outs), .count = 1},
    {.name = "words", .scalar = EV_U16, .offset = offsetof(relay_order, words), .count = 1},
    {.name = "tail_bytes", .scalar = EV_U16, .role = EV_TAIL_PART, .offset = offsetof(relay_order, tail_bytes),
     .count = 1},
};

static const ev_field out_fields[] = {
    {.name = "value", .scalar = EV_U64, .offset = offsetof(hold_out, value), .count = 1},
    {.name = "index", .scalar = EV_U16, .offset = offsetof(hold_out, index), .count = 1},
    {.name = "count", .scalar = EV_U16, .role = EV_TAIL_COUNT, .offset = offsetof(hold_out, count), .count = 1},
    {.name = "reserved", .scalar = EV_U32, .role = EV_RESERVED, .offset = offsetof(hold_out, reserved), .count = 1},
};

static const ev_field word_fields[] = {{.name = "word", .scalar = EV_U64, .offset = 0, .count = 1}};

static const ev_entry empty_entry = {.name = "send.empty", .border = EV_EXTERNAL, .use = EV_CONSUMED};

static const ev_entry order_entry = {.name = "send.order", .border = EV_EXTERNAL, .use = EV_CONSUMED,
                                     .fixed_bytes = sizeof(relay_order), .fields = order_fields, .field_count = 5,
                                     .tail = EV_TAIL_TEXT, .tail_max_bytes = RELAY_TAIL_MAX};

static const ev_entry out_entry = {.name = "hold.out", .border = EV_INTERNAL, .use = EV_CONSUMED,
                                   .fixed_bytes = sizeof(hold_out), .fields = out_fields, .field_count = 4,
                                   .tail = EV_TAIL_RECORDS, .tail_max_bytes = HOLD_WORDS_MOST * WORD_BYTES,
                                   .tail_record_bytes = WORD_BYTES, .tail_fields = word_fields,
                                   .tail_field_count = 1};

static const ev_entry *const hold_entries[] = {&out_entry};
static const ev_entry *const send_entries[] = {&empty_entry, &order_entry};

static const ev_catalog hold_catalog = {.name = "relay.hold", .scope = 1, .entries = hold_entries, .entry_count = 1};
static const ev_catalog relay_foreign_catalog = {.name = "relay.foreign", .scope = EV_SCOPE_FOREIGN,
                                                 .entries = send_entries, .entry_count = 2};
static const ev_catalog send_catalog = {.name = "source.send", .scope = 1, .entries = send_entries, .entry_count = 2};

static unsigned char *reserve_out(ev_out *out, uint64_t value, uint16_t index, uint16_t words) {
    hold_out head = {.value = value, .index = index, .count = words, .reserved = 0};
    unsigned char *bytes = ev_reserve(out, HOLD_OUT, HOLD_FIXED + (uint32_t)words * WORD_BYTES);
    if (bytes == NULL) return NULL;
    memcpy(bytes, &head, sizeof head);
    return bytes + sizeof head;
}

static void emit_outs(ev_out *out, const relay_order *order) {
    for (uint16_t index = 0; index < order->outs; index++) {
        unsigned char *words = reserve_out(out, order->value, index, order->words);
        if (words == NULL) return;
        for (uint16_t word = 0; word < order->words; word++) {
            uint64_t made = order->value * 31u + word + index;
            memcpy(words + word * WORD_BYTES, &made, sizeof made);
        }
        ev_commit(out);
    }
}

static void peek_past(ev_out *out, const ev_head *head, const unsigned char *payload, const relay_order *order) {
    unsigned char *words = reserve_out(out, order->value, 0, 0);
    if (words == NULL) return;
    ev_commit(out);
    words = reserve_out(out, order->value, 1, order->words);
    if (words == NULL) return;
    memcpy(words, payload + head->len, (size_t)order->words * WORD_BYTES);
    ev_commit(out);
}

static void write_input(const ev_head *head, const unsigned char *payload, uint64_t value, bool reseal) {
    unsigned char *bytes = relay_last.area + (payload - relay_last.area);
    unsigned char *record = bytes - PREFIX_BYTES;
    uint32_t size;
    bytes[value % head->len] ^= FLIP_BIT;
    if (!reseal) return;
    memcpy(&size, record + EVSTEP_SIZE_AT, sizeof size);
    rawfile_seal(record, size);
}

static void hold_on_order(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    relay_order order;
    (void)view;
    memcpy(&order, payload, sizeof order);
    relay_last.handled = payload;
    relay_last.calls++;
    if (order.act == RELAY_PEEK) {
        peek_past(out, head, payload, &order);
        return;
    }
    if (order.act == RELAY_WRITE || order.act == RELAY_RESEAL) write_input(head, payload, order.value, order.act == RELAY_RESEAL);
    emit_outs(out, &order);
}

static void hold_on_empty(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    relay_order order = {.value = head->seq, .act = RELAY_QUIET, .outs = EMPTY_OUTS, .words = HOLD_WORDS_MOST,
                          .tail_bytes = 0};
    (void)view;
    relay_last.handled = payload;
    relay_last.calls++;
    emit_outs(out, &order);
}

static void tally_fold(void *state, const ev_head *head, const unsigned char *payload) {
    hold_tally tally;
    memcpy(&tally, state, sizeof tally);
    tally.empties += head->kind == RELAY_EMPTY;
    tally.orders += head->kind == RELAY_ORDER;
    tally.outs += head->kind == HOLD_OUT;
    if (head->kind == RELAY_ORDER) {
        memcpy(&tally.last, payload, sizeof tally.last);
        relay_last.folded = payload;
    }
    memcpy(state, &tally, sizeof tally);
}

static void send_fold(void *state, const ev_head *head, const unsigned char *payload) {
    uint64_t count;
    (void)head;
    (void)payload;
    memcpy(&count, state, sizeof count);
    count++;
    memcpy(state, &count, sizeof count);
}

static const ev_emit order_emits[] = {{.kind = HOLD_OUT, .most = HOLD_OUTS_MOST, .entry = &out_entry}};
static const ev_emit empty_emits[] = {{.kind = HOLD_OUT, .most = EMPTY_OUTS, .entry = &out_entry}};

static const ev_handler hold_handlers[] = {
    {.kind = RELAY_EMPTY, .least = 0, .entry = &empty_entry, .handle = hold_on_empty, .emits = empty_emits,
     .emit_count = 1},
    {.kind = RELAY_ORDER, .least = sizeof(relay_order), .entry = &order_entry, .handle = hold_on_order,
     .emits = order_emits, .emit_count = 1},
};

static const ev_fold tally_folds[] = {
    {.kind = RELAY_EMPTY, .least = 0, .entry = &empty_entry, .fold = tally_fold},
    {.kind = RELAY_ORDER, .least = sizeof(relay_order), .entry = &order_entry, .fold = tally_fold},
    {.kind = HOLD_OUT, .least = sizeof(hold_out), .entry = &out_entry, .fold = tally_fold},
};

static const ev_selector hold_selectors[] = {
    {.name = "hold.tally", .offset = 0, .bytes = sizeof(hold_tally), .folds = tally_folds, .fold_count = 3},
};

static const ev_module hold_module = {.name = "hold.take", .handlers = hold_handlers, .handler_count = 2,
                                      .selectors = hold_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(hold_tally)};

static const ev_fold send_folds[] = {
    {.kind = SOURCE_EMPTY, .least = 0, .entry = &empty_entry, .fold = send_fold},
    {.kind = SOURCE_ORDER, .least = sizeof(relay_order), .entry = &order_entry, .fold = send_fold},
};

static const ev_selector send_selectors[] = {
    {.name = "send.count", .offset = 0, .bytes = sizeof(uint64_t), .folds = send_folds, .fold_count = 2},
};

static const ev_module send_module = {.name = "send.keep", .selectors = send_selectors, .selector_count = 1,
                                      .state_bytes = sizeof(uint64_t)};

static const ev_instance hold_instances[] = {
    {.module = &hold_module, .state = &hold_state, .state_bytes = sizeof(hold_tally)},
};

static const ev_instance send_instances[] = {
    {.module = &send_module, .state = &send_state, .state_bytes = sizeof(uint64_t)},
};

static const ev_subsystem relay_subsystems[] = {
    {.name = "hold", .catalog = &hold_catalog, .instances = hold_instances, .instance_count = 1},
};

static const ev_subsystem source_subsystems[] = {
    {.name = "send", .catalog = &send_catalog, .instances = send_instances, .instance_count = 1},
};

static const ev_kind_ref source_inputs[] = {
    {.kind = SOURCE_EMPTY, .entry = &empty_entry},
    {.kind = SOURCE_ORDER, .entry = &order_entry},
};

static const ev_system relay_system = {.name = "relay", .subsystems = relay_subsystems, .subsystem_count = 1,
                                       .foreign = &relay_foreign_catalog, .step_bytes = RELAY_STEP_BYTES};

static const ev_system source_system = {.name = "source", .subsystems = source_subsystems, .subsystem_count = 1,
                                        .inputs = source_inputs, .input_count = 2, .step_bytes = SOURCE_STEP_BYTES,
                                        .inbox_bytes = 1024, .inbox_inputs = 8};

static const ev_system *const relay_systems[] = {&relay_system, &source_system};

static const ev_route relay_routes[] = {
    {.from = SOURCE_SYSTEM, .from_kind = SOURCE_EMPTY, .into = RELAY_SYSTEM, .into_kind = RELAY_EMPTY,
     .entry = &empty_entry},
    {.from = SOURCE_SYSTEM, .from_kind = SOURCE_ORDER, .into = RELAY_SYSTEM, .into_kind = RELAY_ORDER,
     .entry = &order_entry},
};

const ev_application relay_application = {.name = "relay", .systems = relay_systems, .system_count = 2,
                                          .routes = relay_routes, .route_count = 2};

static const ev_system tight_relay_system = {.name = "relay", .subsystems = relay_subsystems, .subsystem_count = 1,
                                             .foreign = &relay_foreign_catalog, .step_bytes = RELAY_TIGHT_BYTES};

static const ev_system *const tight_relay_systems[] = {&tight_relay_system, &source_system};

static const ev_application tight_relay_application = {.name = "tight_relay", .systems = tight_relay_systems,
                                                       .system_count = 2, .routes = relay_routes, .route_count = 2};

void relay_reset(relay_kit *kit, bool check_states) {
    memset(kit->arena, RELAY_GUARD, sizeof kit->arena);
    memset(kit->arena + RELAY_GUARD_BYTES, 0, RELAY_AREA_BYTES);
    memset(&relay_last, 0, sizeof relay_last);
    relay_last.area = kit->arena + RELAY_GUARD_BYTES;
    evplan_clear_states(&kit->plan, RELAY_SYSTEM);
    evplan_clear_states(&kit->plan, SOURCE_SYSTEM);
    kit->engine = (evstep_engine){.plan = &kit->plan, .check_states = check_states};
    kit->area = (evstep_area){.bytes = kit->arena + RELAY_GUARD_BYTES, .used = 0, .cap = RELAY_AREA_BYTES};
}

static relay_kit *open_with(const ev_application *application, evwire_mode mode) {
    evplan_args args = {.application = application, .mode = mode};
    memset(&the_relay, 0, sizeof the_relay);
    args.tables = (evplan_tables){.kinds = the_relay.kinds, .kind_cap = RELAY_KINDS, .refs = the_relay.refs,
                                  .ref_cap = RELAY_REFS, .instances = the_relay.instances,
                                  .instance_cap = RELAY_INSTANCES};
    the_relay.built = evplan_build(&the_relay.plan, &args, &the_relay.report);
    relay_reset(&the_relay, true);
    return &the_relay;
}

relay_kit *relay_open(void) {
    return open_with(&relay_application, EVWIRE_STRICT);
}

relay_kit *relay_open_tight(void) {
    return open_with(&tight_relay_application, EVWIRE_BENCH);
}

static void set_routed(relay_kit *kit, uint16_t kind, uint32_t len) {
    kit->origin = (rawfile_origin){.system = SOURCE_SYSTEM + 1, .seq = RELAY_ORIGIN_SEQ, .offset = RELAY_ORIGIN_OFFSET,
                                   .crc = relay_origin_crc};
    kit->input = (evstep_input){.system = RELAY_SYSTEM, .stored = true, .origin = &kit->origin,
                                .payload = kit->payload};
    kit->input.head = (ev_head){.len = len, .kind = kind, .reserved = 0, .seq = RELAY_SEQ, .cause = 0,
                                .time_us = relay_time};
}

void relay_order_input(relay_kit *kit, const relay_order *order, const unsigned char *tail) {
    memset(kit->payload, 0, sizeof kit->payload);
    memcpy(kit->payload, order, sizeof *order);
    if (tail != NULL && order->tail_bytes > 0) memcpy(kit->payload + sizeof *order, tail, order->tail_bytes);
    set_routed(kit, RELAY_ORDER, ORDER_FIXED + (uint32_t)order->tail_bytes);
}

void relay_driver_input(relay_kit *kit, const relay_order *order, const unsigned char *tail) {
    relay_order_input(kit, order, tail);
    kit->input.system = SOURCE_SYSTEM;
    kit->input.origin = NULL;
    kit->input.head.kind = SOURCE_ORDER;
}

void relay_empty_input(relay_kit *kit) {
    memset(kit->payload, 0, sizeof kit->payload);
    set_routed(kit, RELAY_EMPTY, 0);
}

evstep_rc relay_run(relay_kit *kit, bool by_reference) {
    if (by_reference) return evstep_run_by_reference(&kit->engine, &kit->input, &kit->area, &kit->result);
    return evstep_run(&kit->engine, &kit->input, &kit->area, &kit->result);
}

static bool filled(const unsigned char *bytes, uint32_t count, unsigned char value) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != value) return false;
    }
    return true;
}

bool relay_guards_hold(const relay_kit *kit) {
    if (!filled(kit->arena, RELAY_GUARD_BYTES, RELAY_GUARD)) return false;
    return filled(kit->arena + RELAY_GUARD_BYTES + RELAY_AREA_BYTES, RELAY_GUARD_BYTES, RELAY_GUARD);
}

bool relay_zero_from(const relay_kit *kit, uint32_t offset) {
    if (offset > RELAY_AREA_BYTES) return false;
    return filled(kit->area.bytes + offset, RELAY_AREA_BYTES - offset, 0);
}

uint32_t relay_running_bytes(const relay_kit *kit, bool by_reference) {
    uint32_t size = PREFIX_BYTES + (kit->input.head.len + WORD_BYTES - 1u) / WORD_BYTES * WORD_BYTES;
    if (by_reference && size < RAWFILE_REFERENCE_BYTES) return RAWFILE_REFERENCE_BYTES;
    return size;
}

static void put_le(unsigned char *bytes, uint64_t value, uint32_t count) {
    memcpy(bytes, &value, count);
}

void relay_reference(const relay_kit *kit, unsigned char *place) {
    uint64_t time_bits;
    memcpy(&time_bits, &kit->input.head.time_us, sizeof time_bits);
    memset(place, 0, RAWFILE_REFERENCE_BYTES);
    put_le(place + 4, RAWFILE_REFERENCE_BYTES, 4);
    put_le(place + 8, kit->input.system + 1u, 2);
    place[10] = RAWFILE_RECEIVED;
    put_le(place + 12, kit->origin.system, 4);
    put_le(place + 16, kit->origin.seq, 8);
    put_le(place + 24, kit->origin.offset, 8);
    put_le(place + 32, kit->input.head.len, 4);
    put_le(place + 36, kit->input.head.kind, 2);
    put_le(place + 40, kit->input.head.seq, 8);
    put_le(place + 56, time_bits, 8);
    put_le(place + 64, kit->origin.crc, 4);
    put_le(place, rawfile_crc32c(place + 4, RAWFILE_REFERENCE_BYTES - 4u), 4);
}

hold_tally relay_tally(void) {
    return hold_state;
}
