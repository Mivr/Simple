#ifndef LIB_DRV_LOOP_SRC_DRVLOOP_INTERNAL_H
#define LIB_DRV_LOOP_SRC_DRVLOOP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/drv/loop/drvloop.h"
#include "lib/drv/loop/drvport.h"

enum { DRVLOOP_SECOND_MS = 1000 };

drv_push_rc drvport_offer(drv_inlet *inlet, const evhost_input *input, evhost_rc *result);
drv_push_rc drvport_resend(drv_inlet *inlet, evhost_rc *result);

int64_t drvloop_now(const drvloop *loop);
drvloop_rc drvloop_stop(drvloop *loop, evhost_rc result);
drvloop_rc drvloop_stopped_code(evhost_rc result);
uint32_t drvloop_tick_wait(const drvloop *loop, int64_t now);
drvloop_rc drvloop_push_ticks(drvloop *loop);
void drvloop_offer_held(drvloop *loop);
void drvloop_offer_first(drvloop *loop);

#endif
