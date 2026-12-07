#ifndef SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_DIRECT_H
#define SYSTEMS_OUTSIDE_D1_D1_REQUEST_TESTS_D1_REQUEST_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/d1/d1_request/tests/d1_request_bench.h"

enum { DIRECT_GO_SEQ = 900, DIRECT_OUT_BYTES = 65536 };

typedef struct direct_setup {
    uint32_t scratch_bytes;
    bool no_venue;
    bool no_room;
} direct_setup;

void d1_request_direct_open(void);
const outside_venue_venue *direct_venue(void);
void d1_request_direct_fold(uint16_t kind, const void *payload, uint32_t length, int64_t time_us);
bool d1_request_direct_go(const outcall_go *outgoing, const direct_setup *setup);
uint32_t d1_request_direct_outputs(void);
const unsigned char *d1_request_direct_output(uint16_t *kind, uint32_t *length);
bool direct_refused(void);
bool d1_request_direct_sent(bench_sent *sent);
bool direct_request(reservations_requested *fixed, const core_str_t texts[BENCH_TEXT_FIELDS], int64_t time_us);
void direct_mirror(const char *uuid, uint8_t status);
outcall_go direct_change_go(uint16_t operation, uint32_t change);

#endif
