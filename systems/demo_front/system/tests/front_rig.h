#ifndef SYSTEMS_DEMO_FRONT_SYSTEM_TESTS_FRONT_RIG_H
#define SYSTEMS_DEMO_FRONT_SYSTEM_TESTS_FRONT_RIG_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"
#include "systems/demo_front/system/front_system.h"

enum { RIG_FILLER = 0, RIG_STANDIN = 1, RIG_FRONT = 2, RIG_SYSTEMS = 3 };

enum { RIG_PARTS_MAX = 32, RIG_ANSWER_MAX = 400000, RIG_TOOLS = 2 };

typedef struct rig_part {
    uint64_t conn;
    uint32_t offset;
    uint32_t bytes;
    uint8_t last;
} rig_part;

extern const ev_application demo_front_rig_application;
extern const declare_table demo_front_rig_standin_table;
extern const char demo_front_rig_standin_text[];
extern const char demo_front_rig_call_body[];
extern const char demo_front_rig_refuse_body[];

bool demo_front_rig_open(void);
void demo_front_rig_close(void);
evhost *demo_front_rig_host(void);
evhost_rc demo_front_rig_run_idle(void);
evhost_rc demo_front_rig_push_call(uint64_t conn, const char *body);
evhost_rc demo_front_rig_push_tick(void);
uint32_t demo_front_rig_parts_of(uint64_t conn, uint32_t *last_count);
uint32_t demo_front_rig_answer_of(uint64_t conn, char *text, uint32_t room);
const void *demo_front_rig_state(uint16_t system, const char *selector);
uint32_t demo_front_rig_open_calls(void);

#endif
