#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evtest/tests/chain.h"

chain_book_state chain_books[CHAIN_COPIES];

static void emit_hop(ev_out *out, uint16_t kind, uint32_t from, uint32_t depth) {
    chain_hop hop = {.from = from, .depth = depth};
    unsigned char *place = ev_reserve(out, kind, sizeof hop);
    if (place == NULL) return;
    memcpy(place, &hop, sizeof hop);
    ev_commit(out);
}

static void act_hop(ev_out *out, uint16_t arg) {
    emit_hop(out, CHAIN_HOP1, arg >= 1 && arg <= CHAIN_HIGH_FROM ? arg : 1u, 1);
}

static void act_quiet(ev_out *out, uint16_t arg) {
    (void)out;
    (void)arg;
}

static void act_undeclared(ev_out *out, uint16_t arg) {
    (void)arg;
    ev_reserve(out, CHAIN_HOP2, sizeof(chain_hop));
}

static void act_too_many(ev_out *out, uint16_t arg) {
    (void)arg;
    emit_hop(out, CHAIN_HOP1, 1, 1);
    emit_hop(out, CHAIN_HOP1, 2, 1);
}

static void act_stray(ev_out *out, uint16_t arg) {
    unsigned char *place = ev_reserve(out, CHAIN_HOP1, sizeof(chain_hop));
    chain_hop hop = {.from = 1, .depth = 1};
    if (place == NULL) return;
    memcpy(place, &hop, sizeof hop);
    place[sizeof hop + arg % CHAIN_STRAY_REACH] = 0x5A;
    ev_commit(out);
}

static void act_write_state(ev_out *out, uint16_t arg) {
    (void)out;
    chain_books[0].tally.weight ^= (uint64_t)arg + 1u;
}

typedef void (*chain_act_fn)(ev_out *out, uint16_t arg);

static const chain_act_fn chain_acts[] = {act_hop, act_quiet, act_undeclared, act_too_many, act_stray, act_write_state};

static void left_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_go order;
    memcpy(&order, payload, sizeof order);
    (void)view;
    (void)head;
    if (order.act <= CHAIN_ACT_HIGH) chain_acts[order.act](out, order.arg);
}

static const ev_emit hop1_emits[] = {{.kind = CHAIN_HOP1, .most = 1, .entry = &chain_hop1_entry}};

static const ev_handler left_handlers[] = {
    {.kind = CHAIN_GO, .least = sizeof(chain_go), .entry = &chain_go_entry, .handle = left_on_go,
     .emits = hop1_emits, .emit_count = 1},
    {.kind = CHAIN_PING, .least = sizeof(chain_go), .entry = &chain_ping_entry, .handle = left_on_go,
     .emits = hop1_emits, .emit_count = 1},
};

const ev_module chain_left_module = {.name = "chain.left", .handlers = left_handlers, .handler_count = 2};

static void right_on_go(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_go order;
    memcpy(&order, payload, sizeof order);
    (void)view;
    (void)head;
    if (order.act == CHAIN_ACT_HOP) emit_hop(out, CHAIN_HOP1, 2, 1);
}

static const ev_handler right_handlers[] = {
    {.kind = CHAIN_GO, .least = sizeof(chain_go), .entry = &chain_go_entry, .handle = right_on_go,
     .emits = hop1_emits, .emit_count = 1},
};

const ev_module chain_right_module = {.name = "chain.right", .handlers = right_handlers, .handler_count = 1};

static void relay_on_hop1(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_hop hop;
    memcpy(&hop, payload, sizeof hop);
    (void)view;
    (void)head;
    emit_hop(out, CHAIN_HOP2, hop.from, 2);
}

static void relay_on_hop2(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_hop hop;
    memcpy(&hop, payload, sizeof hop);
    (void)view;
    (void)head;
    if (hop.from == CHAIN_TRAP_FROM) ev_reserve(out, CHAIN_GO, sizeof(chain_go));
    else emit_hop(out, CHAIN_HOP3, hop.from, 3);
}

static const ev_emit hop2_emits[] = {{.kind = CHAIN_HOP2, .most = 1, .entry = &chain_hop2_entry}};
static const ev_emit hop3_emits[] = {{.kind = CHAIN_HOP3, .most = 1, .entry = &chain_hop3_entry}};

static const ev_handler relay_handlers[] = {
    {.kind = CHAIN_HOP1, .least = sizeof(chain_hop), .entry = &chain_hop1_entry, .handle = relay_on_hop1,
     .emits = hop2_emits, .emit_count = 1},
    {.kind = CHAIN_HOP2, .least = sizeof(chain_hop), .entry = &chain_hop2_entry, .handle = relay_on_hop2,
     .emits = hop3_emits, .emit_count = 1},
};

const ev_module chain_relay_module = {.name = "chain.relay", .handlers = relay_handlers, .handler_count = 2};

static void eye_on_look(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_seen seen = {0};
    uint32_t named_bytes = 0;
    uint32_t other_bytes = 0;
    const unsigned char *named = ev_view_blob(view, payload, &named_bytes);
    const unsigned char *other = ev_view_blob(view, chain_other_hash, &other_bytes);
    unsigned char *place;
    (void)head;
    seen.named_bytes = named_bytes;
    seen.other_bytes = other == NULL ? other_bytes : other_bytes + 1u;
    seen.found = named != NULL && named_bytes == CHAIN_BLOB_BYTES ? 1u : 0u;
    seen.last = named != NULL && named_bytes > 0 ? named[named_bytes - 1u] : 0u;
    place = ev_reserve(out, CHAIN_SEEN, sizeof seen);
    if (place == NULL) return;
    memcpy(place, &seen, sizeof seen);
    ev_commit(out);
}

static const ev_emit seen_emits[] = {{.kind = CHAIN_SEEN, .most = 1, .entry = &chain_seen_entry}};

static const ev_handler eye_handlers[] = {
    {.kind = CHAIN_LOOK, .least = sizeof(chain_look), .entry = &chain_look_entry, .handle = eye_on_look,
     .emits = seen_emits, .emit_count = 1},
};

const ev_module chain_eye_module = {.name = "chain.eye", .handlers = eye_handlers, .handler_count = 1};

static void wake_on_started(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    ev_started started;
    memcpy(&started, payload, sizeof started);
    (void)view;
    (void)head;
    if (started.starts % CHAIN_WAKE_TRAP == 0) {
        ev_reserve(out, CHAIN_HOP2, sizeof(chain_hop));
        return;
    }
    emit_hop(out, CHAIN_HOP1, (uint32_t)(started.starts % CHAIN_HIGH_FROM) + 1u, 1);
}

static const ev_handler wake_handlers[] = {
    {.kind = EV_KIND_STARTED, .least = sizeof(ev_started), .entry = &ev_rt_started_entry, .handle = wake_on_started,
     .emits = hop1_emits, .emit_count = 1},
};

const ev_module chain_wake_module = {.name = "chain.wake", .handlers = wake_handlers, .handler_count = 1};
