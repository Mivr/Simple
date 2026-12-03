#ifndef LIB_MOD_MCPSERVE_REPLY_TESTS_REPLY_FIXTURE_H
#define LIB_MOD_MCPSERVE_REPLY_TESTS_REPLY_FIXTURE_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

extern const ev_module fixture_calls_module;
extern const ev_module fixture_refuser_module;

void fixture_refuse(uint32_t kinds);

#endif
