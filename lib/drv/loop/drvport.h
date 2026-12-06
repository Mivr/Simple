#ifndef LIB_DRV_LOOP_DRVPORT_H
#define LIB_DRV_LOOP_DRVPORT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evhost/evhost.h"

typedef enum drv_push_rc { DRV_PUSHED = 0, DRV_HELD, DRV_STOPPED } drv_push_rc;

typedef struct drv_turn {
    uint32_t wait_ms;
    uint32_t away_ms;
    uint64_t starts;
    bool accept;
    bool low_space;
    uint8_t reserved[6];
} drv_turn;

typedef struct drv_inlet {
    evhost *host;
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t held_len;
    uint16_t held_system;
    uint16_t held_kind;
    bool holding;
    uint8_t last_rc;
    uint8_t reserved[2];
} drv_inlet;

typedef struct drv {
    void *self;
    bool (*take)(void *self, const evhost_delivery *delivery);
    uint32_t (*idle_ms)(const void *self);
    void (*turn)(void *self, const drv_turn *turn);
    bool (*busy)(const void *self);
    drv_inlet *inlet;
} drv;

typedef struct drv_binding {
    uint16_t system;
    uint16_t kind;
    uint8_t driver;
    uint8_t reserved[3];
} drv_binding;

typedef struct drv_tick {
    uint16_t system;
    uint16_t kind;
} drv_tick;

drv_push_rc drv_inlet_push(drv_inlet *inlet, const evhost_input *input);
drv_push_rc drv_inlet_retry(drv_inlet *inlet);
bool drv_inlet_holding(const drv_inlet *inlet);

#endif
