#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/loop/drvport.h"
#include "lib/drv/loop/src/drvloop_internal.h"

static drv_push_rc stopped(drv_inlet *inlet, evhost_rc *result, evhost_rc cause) {
    *result = cause;
    inlet->last_rc = (uint8_t)cause;
    evhost_close(inlet->host);
    return DRV_STOPPED;
}

static bool can_hold(const drv_inlet *inlet, const evhost_input *input) {
    if (inlet->bytes == NULL || input->len > inlet->capacity) return false;
    return input->payload != NULL || input->len == 0;
}

static drv_push_rc hold(drv_inlet *inlet, const evhost_input *input) {
    if (input->len > 0) memcpy(inlet->bytes, input->payload, input->len);
    inlet->held_len = input->len;
    inlet->held_system = input->system;
    inlet->held_kind = input->kind;
    inlet->holding = true;
    return DRV_HELD;
}

drv_push_rc drvport_offer(drv_inlet *inlet, const evhost_input *input, evhost_rc *result) {
    evhost_rc pushed;
    *result = EVHOST_ARG;
    if (inlet == NULL || inlet->host == NULL) return DRV_STOPPED;
    if (input == NULL || inlet->holding) return stopped(inlet, result, EVHOST_ARG);
    pushed = evhost_push(inlet->host, input);
    *result = pushed;
    inlet->last_rc = (uint8_t)pushed;
    if (pushed == EVHOST_OK) return DRV_PUSHED;
    if (pushed == EVHOST_FULL && can_hold(inlet, input)) return hold(inlet, input);
    return stopped(inlet, result, pushed);
}

static evhost_rc push_held(drv_inlet *inlet) {
    evhost_input input = {.system = inlet->held_system, .kind = inlet->held_kind, .len = inlet->held_len,
                          .payload = inlet->bytes};
    evhost_rc pushed = evhost_push(inlet->host, &input);
    inlet->last_rc = (uint8_t)pushed;
    return pushed;
}

drv_push_rc drvport_resend(drv_inlet *inlet, evhost_rc *result) {
    evhost_rc pushed;
    *result = EVHOST_ARG;
    if (inlet == NULL || inlet->host == NULL) return DRV_STOPPED;
    *result = EVHOST_OK;
    if (!inlet->holding) return DRV_PUSHED;
    if (inlet->bytes == NULL || inlet->held_len > inlet->capacity) return stopped(inlet, result, EVHOST_ARG);
    pushed = push_held(inlet);
    *result = pushed;
    if (pushed == EVHOST_FULL) return DRV_HELD;
    if (pushed != EVHOST_OK) return stopped(inlet, result, pushed);
    inlet->holding = false;
    inlet->held_len = 0;
    return DRV_PUSHED;
}

drv_push_rc drv_inlet_push(drv_inlet *inlet, const evhost_input *input) {
    evhost_rc result = EVHOST_OK;
    return drvport_offer(inlet, input, &result);
}

drv_push_rc drv_inlet_retry(drv_inlet *inlet) {
    evhost_rc result = EVHOST_OK;
    return drvport_resend(inlet, &result);
}

bool drv_inlet_holding(const drv_inlet *inlet) {
    return inlet != NULL && inlet->holding;
}
