#ifndef LIB_DRV_SOCKET_TESTS_FIXTURE_H
#define LIB_DRV_SOCKET_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/socket/socket.h"
#include "lib/mod/http/catalog/http_catalog.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { FRONT = 0, FIXTURE_SYSTEMS = 1 };

enum {
    KIND_RECEIVED = EV_SCOPE_KINDS + 0,
    KIND_REFUSED = EV_SCOPE_KINDS + 1,
    KIND_CLOSED = EV_SCOPE_KINDS + 2,
    KIND_SEND = EV_SCOPE_KINDS + 3
};

enum {
    FIXTURE_CONNS = 64,
    FIXTURE_INBOX_INPUTS = 4,
    FIXTURE_INBOX_BYTES = 131072,
    FIXTURE_STEP_BYTES = 524288,
    FIXTURE_PART_BYTES = HTTP_SEND_TAIL_MAX,
    FIXTURE_ANSWER_MAX = 4 * FIXTURE_PART_BYTES,
    FIXTURE_WALL_SECONDS = 1800000000,
    FIXTURE_CLOCK_START_MS = 5000
};

enum {
    NET_CONNS = 12,
    NET_IN_BYTES = 81920,
    NET_OUT_BYTES = FIXTURE_ANSWER_MAX + 1024,
    NET_LISTENER_FD = 3,
    NET_FIRST_FD = 10,
    NET_RESET = 104,
    NET_PIPE = 32,
    NET_AGAIN = 11,
    NET_BADF = 9
};

typedef struct front_state {
    uint64_t received;
    uint64_t refused;
    uint64_t closed;
    uint64_t starts;
    uint64_t answered;
    uint8_t received_of[FIXTURE_CONNS];
    uint8_t refused_of[FIXTURE_CONNS];
    uint8_t closed_of[FIXTURE_CONNS];
    uint8_t reason_of[FIXTURE_CONNS];
    uint32_t sent_of[FIXTURE_CONNS];
    uint16_t status_of[FIXTURE_CONNS];
    uint8_t order[FIXTURE_CONNS];
    uint8_t verdict_of[FIXTURE_CONNS];
} front_state;

typedef struct kit_span {
    uint32_t offset;
    uint32_t total;
    uint32_t bytes;
} kit_span;

enum { NET_CHUNKS = 256 };

typedef struct net_chunk {
    uint64_t at_ms;
    uint32_t end;
    uint32_t reserved;
} net_chunk;

typedef struct net_conn {
    unsigned char inbound[NET_IN_BYTES];
    unsigned char out[NET_OUT_BYTES];
    net_chunk chunks[NET_CHUNKS];
    uint32_t chunk_count;
    uint32_t in_len;
    uint32_t in_taken;
    uint32_t out_len;
    uint32_t window;
    uint32_t client_read;
    uint32_t recv_calls;
    uint32_t closes;
    uint64_t arrive_ms;
    uint64_t end_ms;
    uint64_t reset_ms;
    uint64_t closed_ms;
    uint64_t accepted_ms;
    bool accepted;
    bool closed;
    bool dead;
} net_conn;

extern const ev_application kit_application;
extern const unsigned char *kit_override;
extern uint32_t kit_override_len;
extern front_state kit_front;
extern const signin_store *kit_keys;
extern const signin_pace *kit_pace;
extern net_conn socket_kit_net[NET_CONNS];
extern uint32_t kit_net_count;
extern sock kit_sock;
extern drvloop socket_kit_loop;
extern evhost socket_kit_host;
extern simclock_t socket_kit_clock;
extern simfs_t kit_event_fs;
extern plis_t kit_listener;
extern bool kit_wall_synced;
extern bool kit_busy;
extern bool kit_check_states;
extern bool kit_closes_wait;
extern uint32_t kit_outlets_again;
extern uint32_t kit_outlets;
extern uint32_t net_ready_cost_ms;
extern uint32_t net_idle_waits;

void kit_reset_front(void);
void kit_answer_bytes(uint64_t conn, kit_span span, unsigned char *into);
uint32_t kit_answer_head(uint32_t total, unsigned char *into);
uint32_t socket_kit_bare(uint16_t status, uint8_t allow, unsigned char *into, uint32_t room);

void net_reset(void);
const plis_sys_t *net_sys(void);
net_conn *net_arrive(uint64_t at_ms);
uint32_t net_index(const net_conn *conn);
void net_give(net_conn *conn, const void *bytes, uint32_t len);
void net_give_at(net_conn *conn, uint64_t at_ms, const void *bytes, uint32_t len);
void net_end(net_conn *conn);
void net_end_at(net_conn *conn, uint64_t at_ms);
void net_reset_at(net_conn *conn, uint64_t at_ms);
void net_clock_use(uint64_t (*now)(void), void (*advance)(uint64_t));
void net_client_reads(net_conn *conn);
bool net_writable(const net_conn *conn);
bool net_readable(const net_conn *conn);
void net_died(void);

void socket_kit_reset(void);
bool kit_start(void);
bool kit_restart(void);
void kit_died(void);
drv socket_kit_port(void);
drvloop_rc kit_turn(void);
uint32_t kit_turns(uint32_t count);
uint64_t kit_starts(void);
uint64_t socket_kit_now(void);
void socket_kit_advance(uint64_t millis);
uint32_t kit_queued(void);
bool socket_kit_run(void);
sock_config socket_kit_config(void);
void kit_driver_turn(uint32_t away_ms, bool accept, bool low_space);
void kit_set_free_bytes(uint64_t bytes);
void kit_save(void);
void kit_restore(void);

bool socket_kit_deliver(uint16_t kind, bool again, const void *payload, uint32_t len);
bool kit_deliver_caused(uint16_t kind, uint64_t cause, const void *payload, uint32_t len);
bool kit_send_part(uint64_t conn, kit_span span, uint8_t last);
bool kit_send_again(uint64_t conn, kit_span span, uint8_t last);

enum { KIT_REQUEST_MAX = 81920, KIT_HEADERS_MAX = 12288 };
extern char kit_built[KIT_REQUEST_MAX];
uint32_t kit_post(const char *path, const char *headers, const char *body, uint32_t body_len);
uint32_t kit_initialize(void);
uint32_t kit_raw(const char *text);
uint32_t kit_filler(uint32_t body_len);
uint32_t kit_mcp_headers(uint32_t total);
uint32_t kit_many_headers(uint32_t count);
uint32_t kit_padded(uint32_t pad);
uint32_t socket_kit_request(char plan, uint32_t size, char *into, uint32_t room);
uint32_t kit_request_body(const char *body, uint32_t body_len, char *into, uint32_t room);
net_conn *kit_client(uint64_t at_ms, const char *bytes, uint32_t len);
net_conn *kit_client_plan(char plan, uint32_t size);
uint64_t kit_conn_of(uint32_t counter);
bool kit_reply_is(const net_conn *conn, const unsigned char *bytes, uint32_t len);
bool kit_answer_is(const net_conn *conn, uint32_t counter, uint32_t size);
bool kit_status_is(const net_conn *conn, const char *line);
bool kit_driver_zero(void);
bool kit_driver_holds(const unsigned char *needle, uint32_t len);

#endif
