#ifndef LIB_DRV_LOOP_DRVLOOP_H
#define LIB_DRV_LOOP_DRVLOOP_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/ports/ports.h"
#include "lib/drv/loop/drvport.h"

enum { DRVLOOP_DRIVERS = 8, DRVLOOP_BINDINGS = 128, DRVLOOP_TICKS = 16, DRVLOOP_WAIT_MAX_MS = 1000 };

enum { DRVLOOP_RUN_STEPS = 64 };

typedef enum drvloop_rc { DRVLOOP_OK = 0, DRVLOOP_ARG, DRVLOOP_HOST, DRVLOOP_DRIVER, DRVLOOP_LOW_SPACE } drvloop_rc;

typedef struct drvloop_config {
    evhost *host;
    ports_clock_t mono;
    const drv *drivers;
    const drv_binding *bindings;
    const drv_tick *ticks;
    uint8_t driver_count;
    uint8_t reserved;
    uint16_t binding_count;
    uint16_t tick_count;
    uint16_t reserved_count;
} drvloop_config;

typedef struct drvloop {
    drvloop_config config;
    drv drivers[DRVLOOP_DRIVERS];
    drv_binding bindings[DRVLOOP_BINDINGS];
    drv_tick ticks[DRVLOOP_TICKS];
    drv_inlet tick_inlets[DRVLOOP_TICKS];
    unsigned char tick_space[DRVLOOP_TICKS][16];
    uint64_t last_seq[EV_MAX_SYSTEMS];
    uint64_t turn_ended_ms[DRVLOOP_DRIVERS];
    int64_t next_tick_ms;
    uint32_t missed[DRVLOOP_TICKS];
    evhost_rc host_rc;
    bool stopped;
    bool low_space;
    bool work_left;
} drvloop;

bool drvloop_init(drvloop *loop, const drvloop_config *config);
bool drvloop_deliver(void *context, const evhost_delivery *delivery);
drvloop_rc drvloop_turn(drvloop *loop);
uint32_t drvloop_wait_ms(const drvloop *loop);

#endif
