#ifndef SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_SRC_COUNTS_MEMBERS_GLUE_H
#define SYSTEMS_DEMO_TALLY_COUNTS_COUNTS_MEMBERS_SRC_COUNTS_MEMBERS_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"
#include "systems/demo_tally/counts/counts_members/counts_members.h"

enum { COUNTS_MEMBERS_NONE = COUNTS_MEMBERS_MAX };

const counts_members_book *counts_members_read_members(const ev_view *view);
unsigned char *counts_members_emit_caller_known(ev_out *out, const caller_known *event, uint32_t tail_bytes);
unsigned char *counts_members_emit_caller_refused(ev_out *out, const caller_refused *event, uint32_t tail_bytes);

void counts_members_on_caller_ask(const ev_view *view, const ev_head *head, const caller_ask *event, ev_out *out);
void counts_members_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);
void counts_members_members_on_known(counts_members_book *state, const ev_head *head, const caller_known *event,
                                     ev_bytes tail);

bool counts_members_email_well_formed(core_str_t email);
uint32_t counts_members_find(const counts_members_book *book, core_str_t email);
bool counts_members_held(const counts_member *member);
core_str_t counts_members_held_email(const counts_member *member);
uint32_t counts_members_held_count(const counts_members_book *book);
void counts_members_known(ev_out *out, uint64_t conn, uint32_t person, core_str_t email);
void counts_members_refuse(ev_out *out, uint64_t conn, core_str_t email, uint8_t reason);

#endif
