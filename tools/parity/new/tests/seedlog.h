#ifndef TOOLS_PARITY_NEW_TESTS_SEEDLOG_H
#define TOOLS_PARITY_NEW_TESTS_SEEDLOG_H

#include <stdint.h>

#include "lib/base/core/str.h"

void seedlog_start(void);
void seedlog_text(uint16_t type, uint32_t person, const char *text);
void seedlog_people(void);
core_str_t seedlog_bytes(void);

#endif
