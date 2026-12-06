#ifndef LIB_DRV_CLOCK_SRC_DRVCLOCK_INTERNAL_H
#define LIB_DRV_CLOCK_SRC_DRVCLOCK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/clock/drvclock.h"

bool drvclock_ready(const drvclock *clock_driver);
void drvclock_settle(drvclock *clock_driver);
drvclock_state drvclock_state_of(const drvclock *clock_driver, uint16_t index);
void drvclock_went_in(drvclock_state *state, uint32_t second);
uint64_t drvclock_reading(const drvclock *clock_driver);
uint32_t drvclock_second_at(const drvclock *clock_driver, uint64_t reading);
uint32_t drvclock_sum(uint32_t base, uint32_t seconds);

bool drvclock_take(void *self, const evhost_delivery *delivery);
void drvclock_turn(void *self, const drv_turn *turn);
uint32_t drvclock_idle_ms(const void *self);

#endif
