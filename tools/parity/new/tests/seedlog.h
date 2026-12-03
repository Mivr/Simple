#ifndef TOOLS_PARITY_NEW_TESTS_SEEDLOG_H
#define TOOLS_PARITY_NEW_TESTS_SEEDLOG_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"

enum { SEEDLOG_NOTIFY = 0x0B40, SEEDLOG_NOTIFY_NEXT = 0x0B41 };

void seedlog_start(void);
void seedlog_record(uint16_t type, uint32_t corr, const void *payload, size_t bytes);
void seedlog_text(uint16_t type, uint32_t person, const char *text);
void seedlog_text_in(uint16_t type, uint32_t corr, uint32_t person, const char *text);
uint32_t seedlog_called(uint32_t person, int64_t now);
void seedlog_notify(void);
void seedlog_damage(uint32_t record);
void seedlog_people(void);
core_str_t seedlog_bytes(void);

#endif
