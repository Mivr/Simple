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

chain_reads chain_read;

uint32_t chain_sum(const unsigned char *window, uint32_t bytes) {
    uint32_t sum = 0;
    for (uint32_t index = 0; window != NULL && index < bytes; index++) sum += (index + 1u) * window[index];
    return sum;
}

static void emit_seen(ev_out *out, const chain_seen *seen) {
    unsigned char *place = ev_reserve(out, CHAIN_SEEN, sizeof *seen);
    if (place == NULL) return;
    memcpy(place, seen, sizeof *seen);
    ev_commit(out);
}

static void eye_plain(const ev_view *view, const unsigned char *payload, ev_out *out) {
    chain_seen seen = {0};
    uint32_t named_bytes = 0;
    uint32_t other_bytes = 0;
    const unsigned char *named = ev_view_blob(view, payload, &named_bytes);
    const unsigned char *other = ev_view_blob(view, chain_other_hash, &other_bytes);
    seen.named_bytes = named_bytes;
    seen.other_bytes = other == NULL ? other_bytes : other_bytes + 1u;
    seen.found = named != NULL && named_bytes == CHAIN_BLOB_BYTES ? 1u : 0u;
    seen.last = named != NULL && named_bytes > 0 ? named[named_bytes - 1u] : 0u;
    emit_seen(out, &seen);
}

static uint32_t tail_hashes(const chain_look *look) {
    uint32_t count = look->tail_bytes / EV_BLOB_HASH_BYTES;
    return count > CHAIN_LOOK_HASHES ? CHAIN_LOOK_HASHES : count;
}

static void read_hashes(const ev_view *view, const chain_look *look, const unsigned char *payload) {
    const unsigned char *tail = payload + sizeof *look;
    uint32_t wanted = look->chain != 0 ? 1u : tail_hashes(look);
    memset(&chain_read, 0, sizeof chain_read);
    for (uint32_t index = 0; index < CHAIN_LOOK_HASHES; index++) chain_read.bytes[index] = CHAIN_UNSET_BYTES;
    chain_read.view = view;
    chain_read.window[0] = ev_view_blob(view, payload, &chain_read.bytes[0]);
    for (uint32_t index = 1; index <= wanted && index < CHAIN_LOOK_HASHES; index++) {
        const unsigned char *hash = tail + (index - 1u) * EV_BLOB_HASH_BYTES;
        chain_read.window[index] = ev_view_blob(view, hash, &chain_read.bytes[index]);
    }
}

static void pass_on(ev_out *out, const chain_look *look, const unsigned char *payload) {
    uint32_t rest = tail_hashes(look) - 2u;
    chain_look next = {.tail_bytes = rest * EV_BLOB_HASH_BYTES, .chain = 0};
    const unsigned char *tail = payload + sizeof *look + EV_BLOB_HASH_BYTES;
    unsigned char *place;
    memcpy(next.hash, tail, EV_BLOB_HASH_BYTES);
    place = ev_reserve(out, CHAIN_MORE, (uint32_t)sizeof next + next.tail_bytes);
    if (place == NULL) return;
    memcpy(place, &next, sizeof next);
    memcpy(place + sizeof next, tail + EV_BLOB_HASH_BYTES, next.tail_bytes);
    ev_commit(out);
}

static void eye_scan(const ev_view *view, const chain_look *look, const unsigned char *payload, ev_out *out) {
    chain_seen seen = {0};
    read_hashes(view, look, payload);
    seen.named_bytes = chain_sum(chain_read.window[0], chain_read.bytes[0]);
    seen.other_bytes = chain_sum(chain_read.window[1], chain_read.bytes[1]);
    seen.found = (chain_read.window[0] != NULL) + (chain_read.window[1] != NULL) + (chain_read.window[2] != NULL);
    seen.last = chain_read.window[0] != NULL && chain_read.bytes[0] > 0 ? chain_read.window[0][chain_read.bytes[0] - 1u] : 0u;
    emit_seen(out, &seen);
    if (look->chain != 0 && tail_hashes(look) >= 3u) pass_on(out, look, payload);
}

static void eye_on_look(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_look look;
    memcpy(&look, payload, sizeof look);
    (void)head;
    if (look.tail_bytes == 0) eye_plain(view, payload, out);
    else eye_scan(view, &look, payload, out);
}

static void eye_on_more(const ev_view *view, const ev_head *head, const unsigned char *payload, ev_out *out) {
    chain_look look;
    memcpy(&look, payload, sizeof look);
    (void)head;
    eye_scan(view, &look, payload, out);
}

static const ev_emit seen_emits[] = {{.kind = CHAIN_SEEN, .most = 1, .entry = &chain_seen_entry}};

static const ev_emit look_emits[] = {{.kind = CHAIN_SEEN, .most = 1, .entry = &chain_seen_entry},
                                     {.kind = CHAIN_MORE, .most = 1, .entry = &chain_more_entry}};

static const ev_handler eye_handlers[] = {
    {.kind = CHAIN_LOOK, .least = sizeof(chain_look), .entry = &chain_look_entry, .handle = eye_on_look,
     .emits = look_emits, .emit_count = 2},
    {.kind = CHAIN_MORE, .least = sizeof(chain_look), .entry = &chain_more_entry, .handle = eye_on_more,
     .emits = seen_emits, .emit_count = 1},
};

const ev_module chain_eye_module = {.name = "chain.eye", .handlers = eye_handlers, .handler_count = 2};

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
