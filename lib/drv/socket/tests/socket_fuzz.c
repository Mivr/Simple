#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/socket/src/socket_internal.h"
#include "lib/drv/socket/tests/fixture.h"

enum {
    OPERATIONS_MAX = 16,
    ARRIVALS_MOST = 8,
    OPERATION_KINDS = 15,
    PATIENT_KEY = 0xA5,
    SETTLE_TURNS = 3000,
    READY_COST_MS = 100,
    DIRECT_CONNS = 8,
    PLANS = 5,
    STATE_MOST = SOCK_PHASE_NOTICE + HTTP_CLOSED_UNKNOWN - 1
};

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

typedef struct fuzz_story {
    char plan[NET_CONNS];
    uint32_t size[NET_CONNS];
    bool touched[FIXTURE_CONNS];
    uint32_t changes;
    bool restarted;
    bool failed;
    bool patient;
} fuzz_story;

static fuzz_story story;
static http_received record;
static bool prepared;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint32_t next_pair(fuzz_bytes *bytes) {
    uint32_t high = next_byte(bytes);
    return high << 8 | next_byte(bytes);
}

static uint32_t build_request(fuzz_bytes *bytes, uint32_t index) {
    static const char plans[PLANS] = {'A', 'S', 'R', 'Z', 'N'};
    uint8_t shape = next_byte(bytes);
    story.plan[index] = 0;
    switch (shape % 6u) {
    case 0: return kit_mcp_headers((uint32_t)next_byte(bytes) * 16u);
    case 1: return kit_filler((shape & 0x80u) != 0 ? next_pair(bytes) % 70000u : next_byte(bytes) * 16u);
    case 2: return kit_raw("BREW /mcp HTTP/1.1\r\nHost: app.club.example.test\r\n\r\n");
    case 3: return kit_many_headers(next_byte(bytes));
    case 4: return kit_padded(next_pair(bytes) % 9000u);
    default: break;
    }
    story.plan[index] = plans[(shape >> 3) % PLANS];
    story.size[index] = 1u + (uint32_t)next_byte(bytes) * ((shape & 0x80u) != 0 ? 263u : 16u);
    return socket_kit_request(story.plan[index], story.size[index], kit_built, KIT_REQUEST_MAX);
}

static void arrive(fuzz_bytes *bytes) {
    uint32_t len;
    uint32_t cut;
    uint64_t moment;
    net_conn *conn;
    if (kit_net_count >= ARRIVALS_MOST) return;
    len = build_request(bytes, kit_net_count);
    moment = socket_kit_now() + next_byte(bytes) % 4u * 700u;
    conn = net_arrive(moment);
    require(conn != NULL);
    cut = (uint32_t)((uint64_t)len * next_byte(bytes) / 256u);
    net_give_at(conn, moment, kit_built, cut);
    net_give_at(conn, moment + (uint64_t)next_byte(bytes) * 20u, kit_built + cut, len - cut);
}

static void peer(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    uint64_t moment = socket_kit_now() + (uint64_t)next_byte(bytes) * 40u;
    net_conn *conn;
    if (kit_net_count == 0) return;
    conn = &socket_kit_net[(shape >> 2) % kit_net_count];
    switch (shape & 3u) {
    case 0: net_end_at(conn, moment); break;
    case 1: net_reset_at(conn, moment); break;
    case 2: conn->window = (uint32_t)next_byte(bytes) * 64u; break;
    default: net_client_reads(conn); break;
    }
}

static uint32_t next_offset(uint64_t conn) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &kit_sock.connections[index];
        if (slot->conn == conn) return slot->sent + slot->send_len;
    }
    return 0;
}

static void send_directly(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    uint8_t flags = next_byte(bytes);
    uint32_t counter = 1u + shape % DIRECT_CONNS;
    uint64_t conn = (shape & 0x10u) != 0 ? (kit_starts() + 1u) << 32 | counter : kit_conn_of(counter);
    uint32_t offset = (shape & 0x20u) != 0 ? next_offset(conn) : next_pair(bytes);
    uint32_t total = next_pair(bytes) * 4u;
    uint32_t len = next_pair(bytes);
    story.touched[counter] = true;
    if ((flags & 0x80u) != 0) {
        require(kit_send_again(conn, (kit_span){offset, total, len}, (shape >> 6) & 3u));
        return;
    }
    require(kit_send_part(conn, (kit_span){offset, total, len}, (shape >> 6) & 3u));
}

static void refuse_directly(fuzz_bytes *bytes) {
    ev_step_refused refused;
    uint8_t shape = next_byte(bytes);
    const sock_connection *slot = &kit_sock.connections[(shape >> 1) % SOCK_CONNECTIONS];
    uint64_t cause = (shape & 1u) != 0 ? slot->request_seq : next_byte(bytes);
    memset(&refused, 0, sizeof refused);
    refused.at_seq = cause;
    if ((shape & 1u) != 0 && slot->conn != 0) story.touched[(slot->conn & 0xFFFFFFFFu) % FIXTURE_CONNS] = true;
    if ((shape & 0x80u) != 0) {
        require(socket_kit_deliver(EV_KIND_STEP_REFUSED, true, &refused, sizeof refused));
        return;
    }
    require(kit_deliver_caused(EV_KIND_STEP_REFUSED, cause, &refused, (shape & 0x40u) != 0 ? 8u : sizeof refused));
}

static void receive_directly(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    uint16_t kind = (shape & 0x20u) != 0 ? KIND_REFUSED : KIND_RECEIVED;
    uint32_t len = kind == KIND_REFUSED ? (uint32_t)sizeof(http_refused) : (uint32_t)sizeof record;
    memset(&record, 0, sizeof record);
    record.conn = kit_conn_of(1u + shape % DIRECT_CONNS);
    story.touched[1u + shape % DIRECT_CONNS] = true;
    require(socket_kit_deliver(kind, (shape & 0x80u) != 0, &record, (shape & 0x40u) != 0 ? 8u : len));
}

static void loop_turn(fuzz_bytes *bytes) {
    drvloop_rc turned;
    (void)bytes;
    turned = kit_turn();
    story.failed = story.failed || turned == DRVLOOP_HOST || turned == DRVLOOP_DRIVER || turned == DRVLOOP_ARG;
}

static void driver_turn(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    kit_driver_turn((uint32_t)next_byte(bytes) * 50u, (shape & 1u) != 0, (shape & 2u) != 0);
}

static void run_host(fuzz_bytes *bytes) {
    (void)bytes;
    story.failed = story.failed || !socket_kit_run();
}

static void toggle_busy(fuzz_bytes *bytes) {
    (void)bytes;
    kit_busy = !kit_busy;
}

static void set_space(fuzz_bytes *bytes) {
    uint8_t shape = next_byte(bytes);
    kit_set_free_bytes(shape == 0 ? UINT64_MAX : (uint64_t)shape * 512u);
}

static void advance(fuzz_bytes *bytes) {
    socket_kit_advance((uint64_t)next_byte(bytes) * 60u);
}

static void restart(fuzz_bytes *bytes) {
    (void)bytes;
    if (story.restarted) return;
    story.restarted = true;
    story.failed = story.failed || !kit_restart();
}

static void be_patient(fuzz_bytes *bytes) {
    story.patient = story.patient || next_byte(bytes) == PATIENT_KEY;
}

static void (*const operations[OPERATION_KINDS])(fuzz_bytes *) = {
    arrive,   arrive,      peer,        send_directly, refuse_directly, receive_directly, loop_turn,
    loop_turn, driver_turn, run_host,   toggle_busy,   set_space,       advance,          restart,
    be_patient};

static void check_slot(const sock_connection *slot) {
    uint8_t state = slot->phase & SOCK_STATE_BITS;
    require(state <= STATE_MOST && slot->read_len <= SOCK_READ_BYTES && slot->send_len <= SOCK_EVENT_BYTES);
    if (slot->conn == 0) {
        require(slot->phase == 0 && slot->read_len == 0 && slot->send_len == 0 && slot->sent == 0);
        require(slot->request_seq == 0 && slot->deadline_ms == 0);
        return;
    }
    require(state != SOCK_PHASE_FREE);
    require(slot->conn >> 32 == kit_sock.starts && (slot->conn & 0xFFFFFFFFu) <= kit_sock.counter);
    require((slot->conn & 0xFFFFFFFFu) != 0);
}

static void check_slots(void) {
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        const sock_connection *slot = &kit_sock.connections[index];
        check_slot(slot);
        for (uint32_t other = index + 1u; other < SOCK_CONNECTIONS && slot->conn != 0; other++) {
            require(kit_sock.connections[other].conn != slot->conn);
        }
    }
}

static void check_net(void) {
    for (uint32_t index = 0; index < kit_net_count; index++) {
        const net_conn *conn = &socket_kit_net[index];
        require(conn->closes <= 1u);
        require(conn->out_len == 0 || conn->accepted);
        require(!conn->closed || conn->accepted);
    }
}

static void check_counter(uint32_t counter) {
    const net_conn *conn = &socket_kit_net[counter - 1u];
    uint32_t pushed = kit_front.received_of[counter] + kit_front.refused_of[counter];
    require(pushed <= 1u && kit_front.closed_of[counter] <= pushed);
    if (pushed != 0) require(conn->accepted);
    if (kit_front.closed_of[counter] == 0) return;
    require(kit_front.reason_of[counter] != HTTP_CLOSED_UNKNOWN);
    require(conn->closed && kit_front.sent_of[counter] == conn->out_len);
    if (story.touched[counter] || kit_front.reason_of[counter] != HTTP_CLOSED_SENT) return;
    if (story.plan[counter - 1u] == 'A') require(kit_answer_is(conn, counter, story.size[counter - 1u]));
}

static void check_front(void) {
    if (story.restarted) return;
    require(kit_sock.counter <= kit_net_count);
    for (uint32_t counter = 1; counter <= kit_sock.counter; counter++) check_counter(counter);
    for (uint32_t counter = kit_sock.counter + 1u; counter < FIXTURE_CONNS; counter++) {
        require(kit_front.closed_of[counter] == 0);
    }
}

static void check(void) {
    check_slots();
    check_net();
    check_front();
    require(drv_inlet_holding(&kit_sock.inlet) || kit_sock.inlet.held_len == 0);
    require(net_idle_waits <= story.changes);
}

static bool settled(void) {
    for (uint32_t index = 0; index < kit_net_count; index++) {
        const net_conn *conn = &socket_kit_net[index];
        if (conn->arrive_ms <= socket_kit_now() && !conn->closed) return false;
    }
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) {
        if (kit_sock.connections[index].conn != 0) return false;
    }
    return !drv_inlet_holding(&kit_sock.inlet) && kit_queued() == 0;
}

static void send_late_parts(void) {
    uint64_t dropped = kit_sock.dropped;
    uint64_t closed = kit_front.closed;
    for (uint32_t counter = 1; counter <= kit_sock.counter; counter++) {
        require(kit_send_part(kit_conn_of(counter), (kit_span){0, 0, 1}, 1));
        require(kit_send_part(kit_conn_of(counter), (kit_span){1, 0, 1}, 0));
    }
    require(socket_kit_run());
    require(kit_sock.dropped == dropped + 2u * kit_sock.counter || kit_sock.dropped == UINT32_MAX);
    require(kit_front.closed == closed);
}

static void check_settled(void) {
    require(settled());
    require(kit_driver_zero());
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) require(kit_sock.connections[index].conn == 0);
    send_late_parts();
    if (story.restarted) return;
    for (uint32_t counter = 1; counter <= kit_sock.counter; counter++) {
        require(kit_front.closed_of[counter] == kit_front.received_of[counter] + kit_front.refused_of[counter]);
    }
    check_front();
}

static void end_silence(uint32_t index) {
    const sock_connection *slot = &kit_sock.connections[index];
    uint8_t state = slot->phase & SOCK_STATE_BITS;
    uint32_t offset = slot->sent + slot->send_len;
    if (state != SOCK_PHASE_WAITING && state != SOCK_PHASE_SENDING) return;
    if (slot->send_len != 0 || sock_has(slot, SOCK_LAST_SEEN)) return;
    story.touched[(slot->conn & 0xFFFFFFFFu) % FIXTURE_CONNS] = true;
    story.changes++;
    require(kit_send_part(slot->conn, (kit_span){offset, 0, offset == 0 ? 1u : 0u}, 1));
}

static void settle_turn(void) {
    loop_turn(NULL);
    check();
    if (story.patient || kit_queued() != 0 || drv_inlet_holding(&kit_sock.inlet)) return;
    for (uint32_t index = 0; index < SOCK_CONNECTIONS; index++) end_silence(index);
}

static void settle(void) {
    kit_busy = false;
    kit_set_free_bytes(UINT64_MAX);
    for (uint32_t turn = 0; turn < SETTLE_TURNS && !story.failed && !settled(); turn++) settle_turn();
    if (story.failed || !evhost_is_open(&socket_kit_host)) return;
    check_settled();
}

static void prepare(void) {
    kit_check_states = false;
    socket_kit_reset();
    require(kit_start());
    kit_save();
    prepared = true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    if (!prepared) prepare();
    kit_restore();
    net_ready_cost_ms = READY_COST_MS;
    memset(&story, 0, sizeof story);
    for (uint32_t count = 0; count < OPERATIONS_MAX && bytes.position < bytes.size; count++) {
        operations[next_byte(&bytes) % OPERATION_KINDS](&bytes);
        story.changes++;
        check();
    }
    settle();
    return 0;
}
