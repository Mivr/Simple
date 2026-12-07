#ifndef LIB_DRV_ROOT_TESTS_FIXTURE_BEAT_H
#define LIB_DRV_ROOT_TESTS_FIXTURE_BEAT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/tests/fixture.h"
#include "lib/mod/clock/catalog/clock_catalog.h"

enum {
    BEAT_TICK = EV_SCOPE_KINDS + 0,
    BEAT_WAKE = EV_SCOPE_KINDS + 1,
    BEAT_RECEIVED = EV_SCOPE_KINDS + 2,
    BEAT_REFUSED = EV_SCOPE_KINDS + 3,
    BEAT_CLOSED = EV_SCOPE_KINDS + 4,
    BEAT_SEND = EV_SCOPE_KINDS + 5,
    BEAT_ISSUER = EV_SCOPE_KINDS + 6
};

enum { BEAT_TICKS_KEPT = 64, BEAT_ANSWER_BYTES = 1024, BEAT_DEFAULT_BINDINGS = 7 };

typedef struct beat_log {
    uint32_t count;
    uint32_t others;
    clock_tick ticks[BEAT_TICKS_KEPT];
} beat_log;

typedef struct beat_answer {
    uint32_t len;
    uint32_t reserved;
    char text[BEAT_ANSWER_BYTES];
} beat_answer;

typedef struct beat_state {
    endpoints_state table;
    signin_store keys;
    beat_log log;
} beat_state;

extern beat_state beat_front;
extern bool beat_refuses;
extern uint32_t beat_wake_after;
extern beat_answer beat_client_answer;

void beat_use(void);
void beat_client(const char *request);
uint32_t beat_bound(uint16_t kind, uint8_t slot);

#endif
