#ifndef TOOLS_PARITY_CASES_SHIFTS_SHCASE_FACTS_H
#define TOOLS_PARITY_CASES_SHIFTS_SHCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef enum shcase_facts_kind { SHCASE_FACTS_CALENDAR = 1, SHCASE_FACTS_DROP_FRIDAY = 2 } shcase_facts_kind;

bool shcase_facts_append(ports_kfs_t files, core_str_t name, shcase_facts_kind kind);
size_t shcase_facts_count(shcase_facts_kind kind);

#endif
