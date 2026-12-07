#ifndef TOOLS_PARITY_CASES_MONEY_MOCASE_FACTS_H
#define TOOLS_PARITY_CASES_MONEY_MOCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef enum { MOCASE_FACTS_WEEK = 1, MOCASE_FACTS_RUNNING = 2, MOCASE_FACTS_UNMARKED = 3, MOCASE_FACTS_CROWD = 4 } mocase_facts_kind;

bool mocase_facts_append(ports_kfs_t files, core_str_t name, mocase_facts_kind kind);
size_t mocase_facts_count(mocase_facts_kind kind);

#endif
