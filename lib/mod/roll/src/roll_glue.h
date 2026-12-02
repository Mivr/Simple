#ifndef LIB_MOD_ROLL_SRC_ROLL_GLUE_H
#define LIB_MOD_ROLL_SRC_ROLL_GLUE_H

#include <stdint.h>

#include "lib/mod/roll/catalog/roll_catalog.h"
#include "lib/mod/roll/roll.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

enum { ROLL_SLOT_PRESENT = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0, ROLL_LABEL_MAX = 32 };

const roll_label *roll_read_label(const ev_view *view);
unsigned char *roll_emit_present(ev_out *out, const roll_present *event, uint32_t tail_bytes);

void roll_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out);

#endif
