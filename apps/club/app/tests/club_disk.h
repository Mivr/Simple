#ifndef APPS_CLUB_APP_TESTS_CLUB_DISK_H
#define APPS_CLUB_APP_TESTS_CLUB_DISK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/root/root.h"
#include "lib/sim/hostsim/hostsim.h"
#include "lib/sim/simfs/simfs.h"

enum { CLUB_DISK_FILES = 8, CLUB_DISK_RUN_BYTES = 16777216, CLUB_DISK_STORE_BYTES = 134217728 };

uint64_t club_disk_bytes(const root_config *root);
bool club_disk_ready(hostsim_config *config);
bool club_disk_fault(const simfs_fault_t *fault);
void club_disk_room(uint64_t free_bytes);
void club_disk_room_back(void);
bool club_disk_revive(void);
uint64_t club_disk_steps(void);
uint64_t club_disk_fsyncs(void);

#endif
