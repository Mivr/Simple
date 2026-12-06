#ifndef TOOLS_CONVERT_FRAME_TESTS_FIXTURE_APP_H
#define TOOLS_CONVERT_FRAME_TESTS_FIXTURE_APP_H

#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    EAST = 0,
    WEST = 1,
    FIXTURE_SYSTEMS = 2,
    FIXTURE_OWN = EV_SCOPE_FIRST_SUBSYSTEM * EV_SCOPE_KINDS,
    FIXTURE_FOREIGN = EV_SCOPE_FOREIGN * EV_SCOPE_KINDS,
    LEDGER_CALL = FIXTURE_OWN + 0,
    LEDGER_NOTED = FIXTURE_OWN + 1,
    LEDGER_FIGURE = FIXTURE_OWN + 2,
    BOARD_CALL = FIXTURE_OWN + 0,
    BOARD_POSTED = FIXTURE_OWN + 1,
    WEST_NOTED = FIXTURE_FOREIGN + 0,
    WEST_FIGURE = FIXTURE_FOREIGN + 1,
    AMOUNT_LOW = -1000,
    AMOUNT_HIGH = 1000,
    PERSON_HIGH = 1000000,
    FIGURE_COUNT_HIGH = 8,
    FIXTURE_STEP_BYTES = 2048
};

typedef struct fixture_call {
    uint32_t person;
    uint16_t toolset;
    uint16_t tool;
} fixture_call;

typedef struct fixture_note {
    uint64_t key;
    int32_t amount;
    uint32_t mark;
} fixture_note;

typedef struct fixture_figure {
    uint64_t count;
    int64_t total;
} fixture_figure;

typedef struct fixture_book {
    uint64_t calls;
    uint64_t noted;
    int64_t total;
    uint64_t figures;
    int64_t figure_total;
    uint64_t starts;
} fixture_book;

typedef struct fixture_wall {
    uint64_t calls;
    uint64_t posted;
    uint64_t noted;
    int64_t total;
    uint64_t figures;
    uint64_t starts;
} fixture_wall;

extern const ev_application fixture_app;
extern const ev_application fixture_app_uncalled;
extern const ev_application fixture_app_miscalled;

fixture_book *fixture_book_state(void);
fixture_wall *fixture_wall_state(void);
int64_t fixture_sum(int64_t total, int64_t amount);

#endif
