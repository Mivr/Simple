#ifndef LIB_RT_EVTEST_TESTS_LARGE_FIXTURE_H
#define LIB_RT_EVTEST_TESTS_LARGE_FIXTURE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"
#include "lib/rt/evtest/evtest.h"

enum {
    LARGE_STATE_BYTES = 131072,
    LARGE_STEP_BYTES = 1024,
    LARGE_TIME = 5000
};

enum { LARGE_GO = EV_SCOPE_KINDS, LARGE_BUMP };

enum { LARGE_ACT_BUMP = 0, LARGE_ACT_WRITE_STATE, LARGE_ACT_HIGH = LARGE_ACT_WRITE_STATE };

typedef struct large_go {
    uint32_t act;
    uint32_t position;
} large_go;

typedef struct large_bump {
    uint32_t position;
    uint32_t reserved;
} large_bump;

typedef struct large_table {
    unsigned char bytes[LARGE_STATE_BYTES];
} large_table;

extern const ev_entry large_go_entry;
extern const ev_entry large_bump_entry;
extern const ev_catalog large_catalog;
extern const ev_module large_module;
extern const ev_kind_ref large_inputs[];
extern const uint16_t large_input_count;
extern large_table large_state;

evtest_config large_config(void);
evtest_kit_config large_extra(unsigned char *journal, uint32_t journal_bytes);
bool large_open(evtest_kit *kit, unsigned char *journal, uint32_t journal_bytes);
evtest_event large_event(uint16_t kind, const void *payload, uint32_t len);
evtest_rc large_deliver_go(evtest_kit *kit, uint32_t act, uint32_t position);
evtest_rc large_step_go(evtest_kit *kit, uint32_t act, uint32_t position);
evtest_rc large_fold_bump(evtest_kit *kit, uint32_t position);
const large_table *large_table_of(const evtest *bench);

#endif
