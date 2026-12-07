#ifndef LIB_DRV_LOOP_TESTS_FIXTURE_H
#define LIB_DRV_LOOP_TESTS_FIXTURE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/drvport.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/sim/simclock/simclock.h"
#include "lib/sim/simfs/simfs.h"

enum { TOCK = 0, CALM = 1, ECHO = 2, LONE = 3, FIXTURE_SYSTEMS = 4, FIXTURE_DRIVERS = 2 };

enum {
    TOCK_TICK = EV_SCOPE_KINDS + 0,
    TOCK_ASK = EV_SCOPE_KINDS + 1,
    TOCK_LEFT = EV_SCOPE_KINDS + 2,
    TOCK_RIGHT = EV_SCOPE_KINDS + 3,
    TOCK_LOST = EV_SCOPE_KINDS + 4,
    CALM_ASK = EV_SCOPE_KINDS + 0,
    CALM_DONE = EV_SCOPE_KINDS + 1,
    CALM_NOTE = EV_SCOPE_KINDS + 2,
    CALM_WIDE = EV_SCOPE_KINDS + 3,
    ECHO_TICK = EV_SCOPE_KINDS + 0,
    LONE_TICK = EV_SCOPE_KINDS + 0,
    LONE_ASK = EV_SCOPE_KINDS + 1,
    LONE_RING = EV_SCOPE_KINDS + 2
};

enum { ACT_QUIET = 0, ACT_LEFT = 1, ACT_RIGHT = 2, ACT_LOST = 3, ACT_BOTH = 4, ACT_REFUSE = 5, ACT_HIGH = 7 };

enum {
    FIXTURE_INBOX_INPUTS = 4,
    ECHO_INBOX_INPUTS = 2,
    LONE_INBOX_INPUTS = 1,
    LONE_INBOX_BYTES = 24,
    FIXTURE_INBOX_BYTES = 256,
    FIXTURE_STEP_BYTES = 1024,
    FIXTURE_GROUP_STEPS = 8,
    FIXTURE_REFUSAL_LIMIT = 64,
    FIXTURE_WALL_SECONDS = 1800000000,
    FIXTURE_MONO_START = 5000,
    FIXTURE_FILE_BYTES = 1024 * 1024,
    FAKE_SEEN = 512,
    FAKE_TURNS = 64,
    FAKE_SCRIPT = 32,
    FAKE_HOLD_BYTES = 32,
    TURN_LOG = 256,
    STEP_LOG = 4096
};

typedef struct fixture_ask {
    uint64_t value;
    uint32_t act;
    uint32_t reserved;
} fixture_ask;

typedef struct fixture_note {
    uint64_t value;
} fixture_note;

typedef struct fixture_wide {
    uint64_t value;
    uint64_t mark;
    uint64_t spare;
} fixture_wide;

typedef struct tock_state {
    uint64_t ticks;
    uint64_t seconds;
    uint64_t bad_ticks;
    uint64_t asks;
    uint64_t ask_sum;
    uint64_t starts;
    int64_t last_time_us;
    uint32_t last_missed;
    uint32_t reserved;
} tock_state;

typedef struct calm_state {
    uint64_t inputs;
    uint64_t asks;
    uint64_t ask_sum;
    uint64_t starts;
} calm_state;

typedef struct fake_seen {
    uint16_t system;
    uint16_t kind;
    bool again;
    bool refused;
    uint64_t seq;
    uint64_t value;
} fake_seen;

typedef struct fake_push {
    uint16_t system;
    uint32_t act;
    uint64_t value;
} fake_push;

typedef struct fake_driver {
    uint8_t number;
    fake_seen seen[FAKE_SEEN];
    uint32_t seen_count;
    drv_turn turns[FAKE_TURNS];
    uint32_t turn_count;
    fake_push script[FAKE_SCRIPT];
    uint32_t script_count;
    uint32_t script_next;
    drv_inlet inlet;
    _Alignas(8) unsigned char hold_bytes[FAKE_HOLD_BYTES];
    drv_push_rc last_push;
    uint32_t idle_ms;
    uint32_t spend_ms;
    uint32_t refuse_at;
    bool busy;
    bool answer_again;
    bool offer_first;
    bool spin;
    bool flood;
    bool flood_capped;
    uint16_t flood_system;
    uint32_t flood_left;
    uint32_t spin_left;
    uint32_t spins;
    uint32_t floods;
} fake_driver;

typedef struct step_record {
    uint8_t system;
    uint8_t waiting[FIXTURE_SYSTEMS];
} step_record;

typedef struct fixture_settings {
    drv_binding bindings[DRVLOOP_BINDINGS];
    uint16_t binding_count;
    drv_tick ticks[DRVLOOP_TICKS];
    uint16_t tick_count;
    uint8_t driver_count;
    uint16_t group_steps;
    uint16_t refusal_limit;
    bool check_states;
} fixture_settings;

typedef struct tick_watch {
    bool held_after[DRVLOOP_TICKS];
    bool excused;
    uint32_t late;
    uint32_t held;
    uint32_t checks;
    uint32_t turns;
    uint32_t bounded;
    uint64_t most_steps;
    uint64_t steps_before;
} tick_watch;

extern const ev_application loop_fixture_application;
extern tick_watch fx_watch;
extern tock_state fixture_tock;
extern calm_state fixture_calm;
extern tock_state fixture_echo;
extern tock_state fixture_lone;
extern step_record step_log[STEP_LOG];
extern uint32_t step_log_count;
extern uint64_t step_total;
extern void (*fake_turn_hook)(void);
extern uint8_t take_log[TURN_LOG];
extern uint8_t take_held_log[TURN_LOG];
extern uint32_t first_unoffered;
extern uint32_t take_log_count;

extern fake_driver fake_drivers[FIXTURE_DRIVERS];
extern uint8_t turn_log[TURN_LOG];
extern uint32_t turn_log_count;

extern fixture_settings fx_settings;
extern drvloop fx_loop;
extern evhost loop_fx_host;
extern simfs_t fx_fs;
extern simclock_t fx_wall;
extern evhost_rc fx_opened;

void loop_fixture_reset_states(void);
void fake_reset(void);
drv fake_port(fake_driver *driver);
void fake_script(fake_driver *driver, uint16_t system, uint32_t act, uint64_t value);
uint32_t fake_count(const fake_driver *driver, uint16_t system, uint16_t kind);
bool fake_saw(const fake_driver *driver, uint16_t system, uint64_t seq, bool again);

void loop_fx_reset(void);
void fx_reset_unsynced(void);
drvloop_config fx_loop_config(void);
bool fx_open(void);
bool fx_reopen(void);
void fx_process_died(void);
void fx_advance(uint64_t milliseconds);
void fx_rewind(uint64_t milliseconds);
uint64_t fx_mono(void);
evhost_rc fx_push(uint16_t system, uint32_t act, uint64_t value);
evhost_input fx_input(uint16_t system, uint32_t act, uint64_t value, fixture_ask *ask);
uint64_t fx_file(unsigned char *into, uint64_t cap);
uint64_t fx_file_size(void);
void fx_space_left(uint64_t free_bytes);
void fx_space_back(void);
drvloop_rc loop_fx_turns(uint32_t count, uint64_t step_ms);
void watch_start(void);
drvloop_rc watch_turn(uint64_t step_ms);
drvloop_rc watch_turns(uint32_t count, uint64_t step_ms);
void watch_releases(void);
bool ticks_settled(void);
bool drain_quiet(uint32_t most_turns);
void fake_flood_and_spin(uint8_t number, uint16_t system);
void fx_ring_to(uint8_t number);
uint64_t fx_seconds_so_far(void);

#endif
