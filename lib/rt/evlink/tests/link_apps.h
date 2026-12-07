#ifndef LIB_RT_EVLINK_TESTS_LINK_APPS_H
#define LIB_RT_EVLINK_TESTS_LINK_APPS_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum {
    APP_SUBSYSTEM = EV_SCOPE_KINDS,
    APP_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    ALPHA = 0,
    BETA = 1,
    GAMMA = 2,
    ALPHA_NOTE = APP_SUBSYSTEM + 0,
    ALPHA_MARK = APP_SUBSYSTEM + 1,
    BETA_TICK = APP_SUBSYSTEM + 0,
    BETA_NOTE = APP_FOREIGN + 0,
    BETA_MARK = APP_FOREIGN + 1,
    GAMMA_PING = APP_SUBSYSTEM + 0,
    GAMMA_NOTE = APP_FOREIGN + 0,
    WIDE_SYSTEMS = 16,
    WIDE_SUBSYSTEMS = 5,
    WIDE_OUTLETS = 256,
    WIDE_ROUTES = 256,
    WIDE_NAME_BYTES = 47
};

extern const ev_application evlink_pair_application;
extern const ev_application pair_marked_application;
extern const ev_application pair_mark_backfill_application;
extern const ev_application pair_noted_application;
extern const ev_application pair_grown_application;
extern const ev_application evlink_pair_forked_application;
extern const ev_application evlink_pair_renamed_application;
extern const ev_application pair_bare_application;
extern const ev_application solo_application;
extern const ev_application trio_application;
extern const ev_application trio_less_application;
extern const ev_application evlink_trio_backfill_application;
extern const ev_application trio_alone_application;
extern const ev_application trio_moved_application;
extern const ev_application empty_application;
extern const ev_application shape_application;

extern const ev_entry src_note_entry;
extern const ev_entry src_mark_entry;

const ev_application *evlink_wide_application(void);
const ev_application *wide_bare_application(void);
const char *wide_system_name(uint16_t system);

#endif
