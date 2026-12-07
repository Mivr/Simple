#ifndef SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_DIRECT_H
#define SYSTEMS_OUTSIDE_VIVA_VIVA_REQUEST_TESTS_VIVA_REQUEST_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/outside/viva/viva_request/tests/viva_request_bench.h"

enum { DIRECT_GO_SEQ = 900, DIRECT_OUT_BYTES = 65536 };

typedef struct direct_setup {
    uint32_t scratch_bytes;
    bool no_config;
    bool no_room;
    uint8_t reserved[2];
    int64_t time_us;
} direct_setup;

direct_setup direct_default(void);
void direct_set_config(const viva_parse_config *config);
bool direct_go(const outcall_go *outgoing, const direct_setup *setup);
uint32_t viva_request_direct_outputs(void);
const unsigned char *viva_request_direct_output(uint16_t *kind, uint32_t *length);
bool viva_request_direct_refused(void);
bool direct_sent(bench_sent *sent);

#endif
