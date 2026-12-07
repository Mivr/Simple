#ifndef LIB_DRV_ROOTSLOTS_SRC_ROOTSLOTS_INTERNAL_H
#define LIB_DRV_ROOTSLOTS_SRC_ROOTSLOTS_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/rootslots/rootslots.h"

bool root_slot_add(root_wiring *wiring, const root_wish *wish, uint8_t slot);
bool root_socket_entry(const ev_entry *entry);

#endif
