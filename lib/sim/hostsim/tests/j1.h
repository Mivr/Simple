#ifndef LIB_SIM_HOSTSIM_TESTS_J1_H
#define LIB_SIM_HOSTSIM_TESTS_J1_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/catalog/endpoints_catalog.h"
#include "lib/sim/hostsim/hostsim.h"

enum {
    J1_TICK = EV_SCOPE_KINDS + 0,
    J1_LINE = EV_SCOPE_KINDS + 1,
    J1_RECEIVED = EV_SCOPE_KINDS + 5,
    J1_REFUSED = EV_SCOPE_KINDS + 6,
    J1_CLOSED = EV_SCOPE_KINDS + 7,
    J1_SEND = EV_SCOPE_KINDS + 8,
    J1_REQUEST_1 = EV_SCOPE_KINDS + 9,
    J1_REQUEST_2 = EV_SCOPE_KINDS + 10,
    J1_REPLY = EV_SCOPE_KINDS + 26,
    J1_DECLARE_ROW = EV_SCOPE_KINDS + 27,
    J1_VERDICT = EV_SCOPE_KINDS + 28,
    J1_ISSUER = EV_SCOPE_KINDS + 35,
    J1_OUTCALL_REQUEST = EV_SCOPE_KINDS + 44,
    J1_ANSWERED = EV_SCOPE_KINDS + 45
};

enum {
    J1_TOOL_TICK = EV_SCOPE_KINDS + 0,
    J1_TOOL_ASKED = EV_SCOPE_KINDS + 1,
    J1_TOOL_REPLY = EV_SCOPE_KINDS + 2,
    J1_TOOL_DECLARE_ROW = EV_SCOPE_KINDS + 3,
    J1_FOREIGN_REQUEST = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 0,
    J1_FOREIGN_VERDICT = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS + 1
};

enum { J1_ALPHA = 0, J1_BETA = 1, J1_FRONT = 2, J1_SYSTEMS = 3, J1_TOOL_SLOT = 1, J1_BINDINGS = 8, J1_ROUTES = 8 };

typedef struct j1_echo_book {
    uint64_t asked;
    uint16_t last_system;
    uint16_t last_slot;
    uint16_t last_tool;
    uint16_t reserved;
} j1_echo_book;

extern const ev_system j1_alpha_system;
extern const ev_system j1_beta_system;
extern const ev_system j1_front_system;
extern const ev_application j1_application;
extern const root_binding j1_bindings[J1_BINDINGS];
extern root_config j1_root;
extern hostsim j1_sim;

bool j1_init(void);
const j1_echo_book *j1_book_of(uint16_t system);
const endpoints_state *j1_table(void);
uint32_t j1_call(const char *family, const char *token_name);
uint32_t j1_kinds_in_file(uint16_t system, uint16_t kind);

#endif
