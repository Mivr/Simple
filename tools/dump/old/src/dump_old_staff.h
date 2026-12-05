#ifndef DUMP_OLD_SRC_STAFF_H
#define DUMP_OLD_SRC_STAFF_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/club/staff/shifts/shifts.h"
#include "tools/dump/old/dump_old.h"

enum { DUMP_OLD_STAFF_ID_BYTES = 16 };

bool dump_old_id_follows(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best);
void dump_old_shifts_roster(dump_old_writer *writer, const shifts_slice_t *slice);
#endif
