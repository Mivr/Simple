#ifndef LIB_MOD_DECLARE_TESTS_DECLARE_FIXTURE_H
#define LIB_MOD_DECLARE_TESTS_DECLARE_FIXTURE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"

enum { FIXTURE_SILENT = 0, FIXTURE_ACCEPTS = 1, FIXTURE_TOOLS_ONLY = 2 };

extern const ev_module declare_fixture_refuser_module;
extern const ev_module fixture_table_module;

void declare_fixture_refuse(bool refusing);
void fixture_answer(uint8_t mode);

#endif
