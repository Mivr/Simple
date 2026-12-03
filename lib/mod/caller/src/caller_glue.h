#ifndef LIB_MOD_CALLER_SRC_CALLER_GLUE_H
#define LIB_MOD_CALLER_SRC_CALLER_GLUE_H

#include <stdint.h>

#include "lib/mod/caller/caller.h"
#include "lib/mod/caller/catalog/caller_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum {
    CALLER_SLOT_KNOWN = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0,
    CALLER_SLOT_GONE = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 1
};

void caller_emails_on_known(caller_emails *state, const ev_head *head, const caller_known *event, ev_bytes tail);
void caller_emails_on_gone(caller_emails *state, const ev_head *head, const caller_gone *event);
void caller_emails_on_started(caller_emails *state, const ev_head *head, const ev_started *event);

#endif
