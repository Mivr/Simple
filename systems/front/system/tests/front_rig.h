#ifndef SYSTEMS_FRONT_SYSTEM_TESTS_FRONT_RIG_H
#define SYSTEMS_FRONT_SYSTEM_TESTS_FRONT_RIG_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evhost/evhost.h"
#include "lib/view/declare/declare.h"
#include "systems/front/system/front_system.h"

enum { RIG_STANDIN = 0, RIG_MONEY = 1, RIG_OUTSIDE = 2, RIG_FRONT = 3, RIG_SYSTEMS = 4 };

enum { RIG_PARTS_MAX = 32, RIG_ANSWER_MAX = 400000, RIG_TOOLS = 97, RIG_ROUTES_MAX = 16 };

typedef struct rig_part {
    uint64_t conn;
    uint32_t offset;
    uint32_t bytes;
    uint8_t last;
} rig_part;

extern const ev_application rig_application;
extern const declare_table rig_standin_table;
extern const char rig_standin_text[];
extern const char rig_call_body[];
extern const char rig_refuse_body[];
extern const char rig_notify_body[];
extern const char rig_mark_body[];

bool rig_open(void);
bool rig_open_as(const ev_application *application, bool declared);
bool rig_reopen(const ev_application *application);
bool rig_rest_until_declared(uint32_t *ticks);
void rig_close(void);
evhost *rig_host(void);
evhost_rc rig_run_idle(void);
evhost_rc rig_push_call(uint64_t conn, const char *body);
evhost_rc rig_push_tick(void);
uint32_t rig_parts_of(uint64_t conn, uint32_t *last_count);
uint32_t rig_answer_of(uint64_t conn, char *text, uint32_t room);
const void *rig_state(uint16_t system, const char *selector);
uint32_t rig_open_calls(void);
bool rig_declared(void);

#endif
