#ifndef LIB_DRV_CLOCK_TESTS_KIT_H
#define LIB_DRV_CLOCK_TESTS_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/clock/drvclock.h"
#include "lib/drv/loop/drvloop.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { BAND = 0, SOLO = 1, CALM = 2, KIT_SYSTEMS = 3 };

enum { BEAT = 0, DRUM = 1, HORN = 2, KIT_BINDINGS = 3 };

enum {
    BEAT_TICK = EV_SCOPE_KINDS + 0,
    BEAT_WAKE = EV_SCOPE_KINDS + 1,
    BEAT_ASK = EV_SCOPE_KINDS + 2,
    DRUM_TICK = 2 * EV_SCOPE_KINDS + 0,
    DRUM_WAKE = 2 * EV_SCOPE_KINDS + 1,
    HORN_TICK = EV_SCOPE_KINDS + 0,
    HORN_WAKE = EV_SCOPE_KINDS + 1,
    HORN_ASK = EV_SCOPE_KINDS + 2,
    DESK_ASK = EV_SCOPE_KINDS + 0
};

enum { ACT_QUIET = 0, ACT_WAKE = 1, ACT_REFUSE = 2, ACT_HIGH = 3 };

enum {
    KIT_INBOX_INPUTS = 4,
    SOLO_INBOX_INPUTS = 1,
    KIT_INBOX_BYTES = 256,
    SOLO_INBOX_BYTES = 24,
    KIT_STEP_BYTES = 1024,
    KIT_GROUP_STEPS = 8,
    KIT_REFUSAL_LIMIT = 64,
    KIT_WALL_SECONDS = 1800000000,
    KIT_MONO_START = 5000,
    KIT_TICK_LOG = 512
};

typedef struct kit_ask {
    uint32_t after_s;
    uint32_t act;
    uint32_t from_s;
    uint32_t reserved;
} kit_ask;

typedef struct kit_tally {
    uint64_t ticks;
    uint64_t seconds;
    uint64_t wakes;
    uint64_t asks;
    uint64_t starts;
    clock_tick last;
} kit_tally;

typedef struct kit_seen_tick {
    uint8_t binding;
    clock_tick tick;
} kit_seen_tick;

typedef struct kit_settings {
    drvclock_binding bindings[DRVCLOCK_BINDINGS];
    uint16_t binding_count;
    uint8_t mode;
    bool check_states;
} kit_settings;

extern const ev_application clock_kit_application;
extern kit_tally kit_tallies[KIT_BINDINGS];
extern kit_tally kit_desk;
extern uint32_t kit_drum_every_s;
extern bool kit_drum_refuses;
extern kit_seen_tick kit_ticks[KIT_TICK_LOG];
extern uint32_t kit_tick_count;

extern kit_settings clock_kit_set;
extern drvclock clock_kit_clock;
extern drvloop kit_loop;
extern evhost clock_kit_host;
extern simfs_t clock_kit_fs;
extern evhost_rc kit_opened;

void kit_reset_states(void);
void kit_reset_log(void);
void clock_kit_reset(void);
void kit_mode(uint8_t mode);
bool clock_kit_open(void);
bool clock_kit_restart(void);
void kit_advance(uint64_t milliseconds);
void kit_rewind(uint64_t milliseconds);
void kit_mono_set(uint64_t milliseconds);
uint64_t kit_mono(void);
ports_clock_t kit_mono_port(void);
evhost_rc kit_push(uint16_t system, uint32_t act, uint32_t after_s);
drvloop_rc clock_kit_turn(void);
drvloop_rc clock_kit_turns(uint32_t count, uint64_t step_ms);
bool kit_take(evhost_delivery delivery);
evhost_delivery kit_wake(uint16_t system, uint16_t kind, uint32_t after_s, uint32_t from_s);
evhost_delivery clock_kit_refusal(uint16_t system, uint64_t cause, uint16_t origin_system);
void kit_space_left(uint64_t free_bytes);
void kit_space_back(void);
uint32_t kit_ticks_of(uint8_t binding);
const clock_tick *kit_tick_at(uint8_t binding, uint32_t position);
bool kit_first_ticks_seen(void);
uint32_t kit_now_s(void);

#endif
