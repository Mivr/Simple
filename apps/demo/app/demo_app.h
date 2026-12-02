#ifndef APPS_DEMO_APP_DEMO_APP_H
#define APPS_DEMO_APP_DEMO_APP_H

#include "lib/rt/evdecl/evdecl.h"

enum { DEMO_KIOSK = 0, DEMO_TALLY = 1 };

enum { DEMO_PLAN_KINDS = 15, DEMO_PLAN_REFS = 15, DEMO_PLAN_INSTANCES = 4 };

extern const ev_application demo_application;

#endif
