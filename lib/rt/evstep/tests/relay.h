#ifndef LIB_RT_EVSTEP_TESTS_RELAY_H
#define LIB_RT_EVSTEP_TESTS_RELAY_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evplan/evplan.h"
#include "lib/rt/evstep/evstep.h"
#include "lib/rt/rawfile/rawfile.h"

enum {
    HOLD_OUT = EV_SCOPE_KINDS + 0,
    RELAY_EMPTY = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    RELAY_ORDER = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1,
    SOURCE_EMPTY = EV_SCOPE_KINDS + 0,
    SOURCE_ORDER = EV_SCOPE_KINDS + 1
};

enum { RELAY_SYSTEM = 0, SOURCE_SYSTEM = 1, HOLD_INSTANCE = 0 };

enum {
    RELAY_STEP_BYTES = 4096,
    SOURCE_STEP_BYTES = 1024,
    RELAY_TAIL_MAX = 200,
    HOLD_WORDS_MOST = 16,
    HOLD_OUTS_MOST = 4,
    EMPTY_OUTS = 2,
    RELAY_AREA_BYTES = 8192,
    RELAY_GUARD_BYTES = 64,
    RELAY_GUARD = 0xA5,
    RELAY_KINDS = 16,
    RELAY_REFS = 16,
    RELAY_INSTANCES = 4,
    RELAY_PAYLOAD_BYTES = 256,
    RELAY_SEQ = 70,
    RELAY_ORIGIN_SEQ = 12,
    RELAY_ORIGIN_OFFSET = 4096,
    ORDER_RESERVATION = 1128,
    EMPTY_RESERVATION = 536,
    EMPTY_OUT_BYTES = 192,
    RELAY_TIGHT_BYTES = 148
};

typedef enum { RELAY_QUIET = 0, RELAY_WRITE, RELAY_RESEAL, RELAY_PEEK, RELAY_ACT_COUNT } relay_act;

typedef struct relay_order {
    uint64_t value;
    uint16_t act;
    uint16_t outs;
    uint16_t words;
    uint16_t tail_bytes;
} relay_order;

typedef struct hold_out {
    uint64_t value;
    uint16_t index;
    uint16_t count;
    uint32_t reserved;
} hold_out;

typedef struct hold_tally {
    uint64_t empties;
    uint64_t orders;
    uint64_t outs;
    uint64_t last;
} hold_tally;

typedef struct relay_seen {
    const unsigned char *handled;
    const unsigned char *folded;
    unsigned char *area;
    uint32_t calls;
} relay_seen;

typedef struct relay_kit {
    evplan plan;
    evplan_kind kinds[RELAY_KINDS];
    evplan_ref refs[RELAY_REFS];
    evplan_instance instances[RELAY_INSTANCES];
    evwire_report report;
    evplan_rc built;
    evstep_engine engine;
    evstep_area area;
    evstep_result result;
    evstep_input input;
    rawfile_origin origin;
    _Alignas(8) unsigned char arena[RELAY_GUARD_BYTES + RELAY_AREA_BYTES + RELAY_GUARD_BYTES];
    _Alignas(8) unsigned char payload[RELAY_PAYLOAD_BYTES];
} relay_kit;

extern relay_seen relay_last;
extern const ev_application relay_application;
extern const int64_t relay_time;
extern const uint32_t relay_origin_crc;

relay_kit *relay_open(void);
relay_kit *relay_open_tight(void);
void relay_reset(relay_kit *kit, bool check_states);
void relay_order_input(relay_kit *kit, const relay_order *order, const unsigned char *tail);
void relay_empty_input(relay_kit *kit);
void relay_driver_input(relay_kit *kit, const relay_order *order, const unsigned char *tail);
evstep_rc relay_run(relay_kit *kit, bool by_reference);
bool relay_guards_hold(const relay_kit *kit);
bool relay_zero_from(const relay_kit *kit, uint32_t offset);
uint32_t relay_running_bytes(const relay_kit *kit, bool by_reference);
void relay_reference(const relay_kit *kit, unsigned char *place);
hold_tally relay_tally(void);

#endif
