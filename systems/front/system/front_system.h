#ifndef SYSTEMS_FRONT_SYSTEM_FRONT_SYSTEM_H
#define SYSTEMS_FRONT_SYSTEM_FRONT_SYSTEM_H

#include "lib/rt/evdecl/evdecl.h"

enum { FRONT_SYSTEM_NUMBER = 4, FRONT_SUBSYSTEM_SLOT = 1, FRONT_INSTANCES = 9, FRONT_NOTIFY_INSTANCES = 3,
       FRONT_SHARED_INSTANCES = 1 };

extern const ev_system front_system;

#endif
