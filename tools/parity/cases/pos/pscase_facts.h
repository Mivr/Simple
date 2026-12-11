#ifndef TOOLS_PARITY_CASES_POS_PSCASE_FACTS_H
#define TOOLS_PARITY_CASES_POS_PSCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef enum { PSCASE_FACTS_MENU = 1, PSCASE_FACTS_BULK = 2 } pscase_facts_kind;

enum { PSCASE_BULK_ITEMS = 300, PSCASE_BULK_CHANGES = 130, PSCASE_BULK_GROUPS = 64 };

bool pscase_facts_append(ports_kfs_t files, core_str_t name, pscase_facts_kind kind);

#endif
