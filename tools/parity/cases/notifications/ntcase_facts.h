#ifndef TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_FACTS_H
#define TOOLS_PARITY_CASES_NOTIFICATIONS_NTCASE_FACTS_H

#include <stdbool.h>
#include <stddef.h>

#include "lib/base/core/str.h"
#include "lib/base/ports/ports.h"

typedef enum { NTCASE_FACTS_STORY = 1, NTCASE_FACTS_MANY = 2 } ntcase_facts_kind;

enum { NTCASE_MANY_OPENED = 400 };

bool ntcase_facts_append(ports_kfs_t files, core_str_t name, ntcase_facts_kind kind);
size_t ntcase_facts_count(ntcase_facts_kind kind);

#endif
