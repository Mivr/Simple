#include "apps/club/clubd/clubd_root.h"
#include "lib/sim/hostsim/hostsim.h"
#include "tools/bench/perf/perf.h"

static evhost_config wide_host;
static root_config wide_root;
static _Alignas(8) unsigned char wide_memory[PERF_WIDE_MEMORY_BYTES];

const root_config *perf_wide_root(uint32_t group_bytes) {
    if (group_bytes < club_host.group_bytes || group_bytes > PERF_WIDE_GROUP_MOST) {
        return NULL;
    }
    wide_host = club_host;
    wide_host.group_bytes = group_bytes;
    wide_host.memory = (evhost_memory){wide_memory, sizeof wide_memory};
    if (evhost_memory_bytes(&wide_host) > sizeof wide_memory) {
        return NULL;
    }
    wide_root = clubd_root_config;
    wide_root.host = &wide_host;
    return &wide_root;
}

static const root_config *root_or_club(const root_config *root) {
    return root == NULL ? &clubd_root_config : root;
}

uint64_t perf_sim_disk_bytes(const root_config *root, uint64_t loaded_bytes) {
    uint64_t mark = hostsim_push_mark(root_or_club(root));
    if (mark == 0 || loaded_bytes > UINT64_MAX - PERF_RUN_BYTES - mark) {
        return 0;
    }
    return mark + loaded_bytes + PERF_RUN_BYTES;
}

bool perf_sim_room_kept(ports_kfs_t files, const root_config *root) {
    uint64_t free_bytes = 0;
    uint64_t mark = hostsim_push_mark(root_or_club(root));
    if (files.ops == NULL || files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) {
        return false;
    }
    return mark != 0 && free_bytes >= mark;
}
