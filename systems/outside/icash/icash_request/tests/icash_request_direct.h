#ifndef SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_DIRECT_H
#define SYSTEMS_OUTSIDE_ICASH_ICASH_REQUEST_TESTS_ICASH_REQUEST_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/icash/icash_request/tests/icash_request_bench.h"

enum { DIRECT_GO_SEQ = 900, DIRECT_OUT_BYTES = 65536, DIRECT_OUTPUTS = 4 };

typedef struct direct_setup {
    uint32_t scratch_bytes;
    uint8_t reads;
    bool no_room;
} direct_setup;

typedef struct direct_output {
    uint16_t kind;
    uint32_t length;
    const unsigned char *payload;
} direct_output;

void icash_request_direct_open(void);
icash_request_session *direct_session(void);
const outside_money_money *icash_request_direct_money(void);
void direct_set_money(const outside_money_money *money);
void direct_fold_money(uint16_t kind, const void *payload, uint32_t length);
void direct_fold_session(uint16_t kind, const void *payload, uint32_t length);
bool icash_request_direct_go(const outcall_go *outgoing, const direct_setup *setup);
uint32_t direct_outputs(void);
direct_output direct_output_at(uint32_t index);
bool icash_request_direct_refused(void);
bool icash_request_direct_sent(bench_sent *sent);

#endif
