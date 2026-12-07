#ifndef LIB_DRV_ROOT_SRC_ROOT_PRODUCTION_H
#define LIB_DRV_ROOT_SRC_ROOT_PRODUCTION_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/io/httpsx/httpsx.h"
#include "lib/io/posix_net/posix_net.h"

typedef struct root_flock {
    int32_t descriptor;
    char path[ROOT_PATH_BYTES];
} root_flock;

typedef struct root_httpsx {
    httpsx_t client;
    pnet_sys_t shim;
    const pnet_sys_t *net;
    bool connect_began;
    uint8_t reserved[7];
    _Alignas(16) unsigned char heap[HTTPSX_HEAP_BYTES];
    char outgoing[HTTPSX_OUT_BYTES];
    char incoming[HTTPSX_IN_BYTES];
} root_httpsx;

ports_lock_t root_flock_port(root_flock *lock);
bool root_httpsx_init(root_httpsx *transport, const pnet_sys_t *net, ports_clock_t clock, ports_wall_t wall);
root_exchanger root_httpsx_transport(root_httpsx *transport);

#endif
