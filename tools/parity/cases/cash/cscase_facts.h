#ifndef TOOLS_PARITY_CASES_CASH_CSCASE_FACTS_H
#define TOOLS_PARITY_CASES_CASH_CSCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

bool cscase_facts_append(ports_kfs_t files, core_str_t name);
size_t cscase_facts_count(void);

#endif
