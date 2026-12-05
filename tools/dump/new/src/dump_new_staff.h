#ifndef DUMP_NEW_SRC_STAFF_H
#define DUMP_NEW_SRC_STAFF_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/venue/staff/shifts/shifts.h"
#include "tools/dump/new/dump_new.h"

enum { DUMP_NEW_STAFF_ID_BYTES = 16 };

bool dump_new_id_follows(const uint8_t *candidate, const uint8_t *previous, const uint8_t *best);
void dump_new_roster(dump_new_writer *writer, const shifts_roster *roster);

#endif
