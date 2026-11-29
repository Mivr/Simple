#ifndef KEYSYNC_SRC_INTERNAL_H
#define KEYSYNC_SRC_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/ev/ev.h"
#include "lib/rt/rxwire/rxwire.h"

const ev_type_t *keysync_row(uint16_t id);

void keysync_emit(rx_emit_t *out, const ev_t *cause, uint16_t type, const void *payload, size_t n);

bool keysync_waited(int64_t now_utc, int64_t since_utc, int64_t gap_s);
#endif
