#ifndef LIB_RT_EVREPLAY_TESTS_REPLAY_HOST_H
#define LIB_RT_EVREPLAY_TESTS_REPLAY_HOST_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evreplay/tests/replay_kit.h"

typedef struct host_state {
    host_setup setup;
    evplan plan;
    rawfile file;
    rawfile_guard guard;
    evlink links;
    uint64_t next_seq[EV_MAX_SYSTEMS];
    bool inbox_next[EV_MAX_SYSTEMS];
    uint16_t last_system;
    uint16_t refused_system;
    bool refused;
    uint32_t used;
    uint32_t last_start;
    kit_ask inbox[KIT_INBOX];
    uint32_t inbox_count;
    uint64_t conv_seq[EV_MAX_SYSTEMS];
} host_state;

extern host_state host;
extern unsigned char host_area[KIT_SLOT_BYTES];

int64_t host_clock(void);
rawfile_open_args host_file_args(bool import);
bool host_commit(void);
bool host_commit_bytes(uint32_t bytes);
bool host_step(const evstep_input *input);
bool host_fits(uint16_t system);
evlink *host_links(void);

#endif
