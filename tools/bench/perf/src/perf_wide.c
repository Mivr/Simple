#include "apps/club/clubd/clubd_root.h"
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
