#ifndef TOOLS_PARITY_CASES_LABOUR_LBCASE_FACTS_H
#define TOOLS_PARITY_CASES_LABOUR_LBCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef enum lbcase_facts_kind { LBCASE_FACTS_SCENE = 1, LBCASE_FACTS_BUSY = 2 } lbcase_facts_kind;

bool lbcase_facts_append(ports_kfs_t files, core_str_t name, lbcase_facts_kind kind);
size_t lbcase_facts_count(lbcase_facts_kind kind);

#endif
