#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_TABLE_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_TABLE_H

#include "lib/view/declare/declare.h"

enum { FRONT_FAMILIES = 15, FRONT_ACTIONS = 99, FRONT_ENDPOINTS = 1, FRONT_TOOLS = 2 };

extern const declare_server front_server;
extern const declare_tool front_tools[];
extern const declare_family front_families[];
extern const declare_action front_actions[];
extern const declare_endpoint front_endpoints[];
extern const declare_table front_table;

#endif
