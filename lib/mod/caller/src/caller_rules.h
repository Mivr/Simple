#ifndef LIB_MOD_CALLER_SRC_CALLER_RULES_H
#define LIB_MOD_CALLER_SRC_CALLER_RULES_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/caller/caller.h"
#include "lib/rt/evcontract/evcontract.h"

enum { CALLER_NO_ENTRY = 65535 };

uint32_t caller_held_count(const caller_emails *state);
uint32_t caller_find_person(const caller_emails *state, uint32_t person);
uint32_t caller_find_email(const caller_emails *state, core_str_t email);
bool caller_email_admitted(const caller_known *event, ev_bytes tail);
void caller_write_entry(caller_entry *entry, uint32_t person, core_str_t email);
void caller_remove_entry(caller_emails *state, uint32_t index);
void caller_count_up(uint32_t *counter);

#endif
