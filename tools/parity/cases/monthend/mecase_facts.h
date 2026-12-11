#ifndef TOOLS_PARITY_CASES_MONTHEND_MECASE_FACTS_H
#define TOOLS_PARITY_CASES_MONTHEND_MECASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

bool mecase_facts_append(ports_kfs_t files, core_str_t name);
size_t mecase_facts_count(void);

#endif
