#include <stddef.h>

#include "apps/club/app/tests/club_disk.h"

static simfs_t disk;
static uint64_t disk_bytes;
static _Alignas(16) unsigned char disk_store[CLUB_DISK_STORE_BYTES];

uint64_t club_disk_bytes(const root_config *root) {
    uint64_t mark = hostsim_push_mark(root);
    if (mark == 0 || mark > UINT64_MAX - CLUB_DISK_RUN_BYTES) return 0;
    return mark + CLUB_DISK_RUN_BYTES;
}

bool club_disk_ready(hostsim_config *config) {
    size_t need;
    disk_bytes = club_disk_bytes(config->root);
    need = simfs_storage_bytes(CLUB_DISK_FILES, (size_t)disk_bytes);
    if (disk_bytes == 0 || need == 0 || need > sizeof disk_store) return false;
    if (!simfs_init(&disk, disk_store, need, CLUB_DISK_FILES, (size_t)disk_bytes)) return false;
    config->data = simfs_port(&disk);
    return true;
}

bool club_disk_fault(const simfs_fault_t *fault) {
    return simfs_fault(&disk, fault);
}

static uint64_t free_now(void) {
    ports_kfs_t files = simfs_port(&disk);
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return 0;
    return free_bytes;
}

void club_disk_room(uint64_t free_bytes) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_NO_SPACE, .arg = 0};
    club_disk_room_back();
    fault.arg = disk_bytes - free_now() + free_bytes;
    (void)simfs_fault(&disk, &fault);
}

void club_disk_room_back(void) {
    (void)simfs_fault(&disk, &(simfs_fault_t){.kind = SIMFS_FAULT_NONE, .arg = 0});
}

bool club_disk_revive(void) {
    return simfs_revive(&disk);
}

uint64_t club_disk_steps(void) {
    return simfs_steps(&disk);
}

uint64_t club_disk_fsyncs(void) {
    return simfs_fsyncs(&disk);
}
