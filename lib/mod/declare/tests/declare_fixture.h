#ifndef LIB_MOD_DECLARE_TESTS_DECLARE_FIXTURE_H
#define LIB_MOD_DECLARE_TESTS_DECLARE_FIXTURE_H

#include <stdbool.h>

#include "lib/rt/evdecl/evdecl.h"

extern const ev_module fixture_refuser_module;

void fixture_refuse(bool refusing);

#endif
