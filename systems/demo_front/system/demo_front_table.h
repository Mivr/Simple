#ifndef SYSTEMS_DEMO_FRONT_SYSTEM_DEMO_FRONT_TABLE_H
#define SYSTEMS_DEMO_FRONT_SYSTEM_DEMO_FRONT_TABLE_H

#include "lib/view/declare/declare.h"

enum { DEMO_FRONT_FAMILIES = 1, DEMO_FRONT_ACTIONS = 2, DEMO_FRONT_ENDPOINTS = 1 };

extern const declare_server demo_front_server;
extern const declare_family demo_front_families[];
extern const declare_action demo_front_actions[];
extern const declare_endpoint demo_front_endpoints[];
extern const declare_table demo_front_table;

#endif
