#ifndef LIB_RT_EVTEST_TESTS_REST_H
#define LIB_RT_EVTEST_TESTS_REST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evtest/evtest.h"

enum {
    REST_AREA_BYTES = 4096,
    REST_SCRATCH_BYTES = 64,
    REST_JOURNAL_BYTES = 8192,
    REST_STEP_BYTES = 1024,
    REST_COPIES = 2,
    REST_RECORDS = 64,
    REST_PAYLOAD_CAP = 64,
    REST_KNOCKS_MOST = 3,
    REST_WALL_SECONDS = 1800000000,
    REST_WALL_MS = 125,
    REST_TICK_MS = 1500,
    WAIT_SPAN_US = 30000000
};

enum { TOWER = 0, FAR = 1 };

enum {
    REST_KNOCK = EV_SCOPE_KINDS,
    REST_HELLO,
    WAIT_ASK,
    WAIT_REQUEST,
    WAIT_ANSWER,
    WAIT_TICK,
    WAIT_SETTLED,
    REST_TOOK,
    REST_SENT = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS
};

enum { DOCK_PUSH = EV_SCOPE_KINDS, DOCK_SENT };

enum { WAIT_ANSWERED = 1, WAIT_UNKNOWN = 2, WAIT_NO_ANSWER = 3 };

enum { REST_GREETER = 1, REST_IDLE = 2, REST_WAITER = 4, REST_TAKER = 8, REST_ALL = 15 };

typedef struct rest_knock {
    uint32_t count;
    uint32_t reserved;
} rest_knock;

typedef struct rest_note {
    uint64_t value;
} rest_note;

typedef struct wait_answer {
    uint64_t ticket;
    uint64_t value;
} wait_answer;

typedef struct wait_settled {
    uint64_t ticket;
    uint64_t value;
    uint16_t outcome;
    uint16_t reserved;
    uint32_t spare;
} wait_settled;

typedef struct rest_took {
    uint64_t value;
    uint64_t seq;
    uint64_t cause;
    int64_t time_us;
    uint32_t len;
    uint16_t system;
    uint16_t base;
} rest_took;

typedef struct rest_hellos {
    uint64_t starts_seen;
    uint64_t last_starts;
    uint64_t hellos;
    uint64_t last_hello;
} rest_hellos;

typedef struct wait_book {
    uint64_t ticket;
    int64_t due_us;
    uint64_t settled;
    uint64_t value;
    uint32_t open;
    uint32_t outcome;
} wait_book;

typedef struct rest_taken {
    uint64_t count;
    rest_took last;
} rest_taken;

typedef struct dock_book {
    uint64_t count;
    uint64_t sum;
} dock_book;

typedef struct rest_states {
    rest_hellos hellos;
    wait_book wait;
    rest_taken taken;
    dock_book dock;
} rest_states;

typedef struct rest_knobs {
    uint64_t refuse_at_starts;
} rest_knobs;

typedef struct rest_record {
    rawfile_type type;
    ev_head head;
    unsigned char payload[REST_PAYLOAD_CAP];
} rest_record;

extern rest_knobs rest_knob;
extern rest_states rest_copies[REST_COPIES];
extern const ev_entry rest_knock_entry;
extern const ev_entry rest_hello_entry;
extern const ev_entry wait_ask_entry;
extern const ev_entry wait_request_entry;
extern const ev_entry wait_answer_entry;
extern const ev_entry wait_tick_entry;
extern const ev_entry wait_settled_entry;
extern const ev_entry rest_took_entry;
extern const ev_entry dock_push_entry;
extern const ev_entry dock_sent_entry;
extern const ev_catalog tower_rest_catalog;
extern const ev_catalog tower_foreign_catalog;
extern const ev_catalog far_dock_catalog;
extern const ev_module rest_greeter_module;
extern const ev_module rest_idle_module;
extern const ev_module rest_waiter_module;
extern const ev_module rest_taker_module;
extern const ev_module dock_sender_module;
extern const ev_kind_ref rest_kit_inputs[];
extern const uint16_t rest_kit_input_count;
extern evhost rest_host;

void rest_reset(void);
const ev_subsystem *rest_subsystem(uint32_t parts, uint32_t copy);
bool rest_open(evtest_kit *kit, const char *module, uint32_t parts);
const ev_application *rest_application(uint32_t parts);
evtest_event rest_event(uint16_t kind, const void *payload, uint32_t len, int64_t time_us);
evtest_rc rest_step_note(evtest_kit *kit, uint16_t kind, uint64_t value, int64_t time_us);
evtest_rc rest_step_answer(evtest_kit *kit, uint64_t ticket, uint64_t value, int64_t time_us);
const wait_book *rest_wait_of(const evtest *bench);

void rest_host_reset(bool wall_known);
evhost_rc rest_host_open(uint32_t parts);
void rest_host_close(void);
evhost_rc rest_host_push(uint16_t system, uint16_t kind, const void *payload, uint32_t len);
evhost_rc rest_host_drain(void);
uint32_t rest_host_walk(uint16_t system, rest_record *records, uint32_t cap);
int64_t rest_wall_us(int64_t seconds, int64_t milliseconds);
bool rest_journal_is(const evtest_kit *kit, const rest_record *records, uint32_t count);
bool rest_outputs_are(const evtest *bench, const rest_record *records, uint32_t count);
bool rest_states_same(void);

#endif
