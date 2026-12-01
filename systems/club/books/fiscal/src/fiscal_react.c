#include <string.h>

#include "systems/club/books/fiscal/src/fiscal_internal.h"

static void append(rx_emit_t *out, const ev_t *input, ev_t *event) {
    event->h.corr = input->h.corr;
    event->h.mono_ms = input->h.mono_ms;
    if (out->ev != NULL && out->n < out->cap) {
        out->ev[out->n++] = *event;
    } else if (out->n <= out->cap && out->cap < UINT8_MAX) {
        out->n = (uint8_t)(out->cap + 1u);
    }
}

void fiscal_emit(rx_emit_t *out, const ev_t *input, uint16_t type, const void *payload, size_t bytes) {
    ev_t fact;
    if (!ev_put(&fact, fiscal_row(type), payload, bytes)) return;
    append(out, input, &fact);
}

void fiscal_refuse(rx_emit_t *out, const ev_t *command, const fiscal_rejected_t *rejected) {
    fiscal_rejected_t fact = *rejected;
    fact.command = command->h.type;
    memset(fact.reserved, 0, sizeof fact.reserved);
    fiscal_emit(out, command, FISCAL_REJECTED, &fact, sizeof fact);
}

bool fiscal_fixed_equal(const fiscal_device_t *held, const fiscal_device_t *device) {
    return held->serial_len == device->serial_len && held->memory_len == device->memory_len &&
           memcmp(held->serial, device->serial, sizeof held->serial) == 0 &&
           memcmp(held->memory, device->memory, sizeof held->memory) == 0 && held->vendor == device->vendor &&
           held->mirror == device->mirror && held->register_kind == device->register_kind;
}

static int32_t last_day_of(const fiscal_device_t *device) {
    return device->to_day == 0 ? FISCAL_DAY_MAX : device->to_day;
}

bool fiscal_serial_overlaps(const fiscal_slice_t *slice, const fiscal_device_t *device) {
    uint32_t used = fiscal_devices_used(slice), position;
    for (position = 0; position < used; position++) {
        const fiscal_device_t *other = &slice->devices[position];
        if (position + 1u == device->device || other->serial_len != device->serial_len) continue;
        if (memcmp(other->serial, device->serial, sizeof other->serial) != 0) continue;
        if (other->from_day <= last_day_of(device) && device->from_day <= last_day_of(other)) return true;
    }
    return false;
}

static uint8_t device_problem(const fiscal_slice_t *slice, const fiscal_device_t *device) {
    uint8_t problem = fiscal_device_problem(device);
    const fiscal_device_t *held = fiscal_device(slice, device->device);
    if (problem != FISCAL_VALID) return problem;
    if (device->device != 0 && held == NULL) return FISCAL_REJECT_UNKNOWN;
    if (held != NULL && !fiscal_fixed_equal(held, device)) return FISCAL_REJECT_FIXED;
    if (fiscal_serial_overlaps(slice, device)) return FISCAL_REJECT_BAD_FIELD;
    return FISCAL_VALID;
}

static void refuse_device(rx_emit_t *out, const ev_t *command, const fiscal_device_t *device, uint8_t reason) {
    fiscal_rejected_t rejected;
    memset(&rejected, 0, sizeof rejected);
    rejected.device = device->device;
    rejected.reason = reason;
    fiscal_refuse(out, command, &rejected);
}

void fiscal_react_device(const fiscal_slice_t *slice, const ev_t *command, rx_emit_t *out) {
    fiscal_device_t device;
    const fiscal_device_t *held;
    uint8_t problem;
    if (!ev_get(command, fiscal_row(FISCAL_PUT_DEVICE), &device, sizeof device)) return;
    problem = device_problem(slice, &device);
    if (problem != FISCAL_VALID) {
        refuse_device(out, command, &device, problem);
        return;
    }
    held = fiscal_device(slice, device.device);
    if (held != NULL && memcmp(held, &device, sizeof device) == 0) return;
    if (held == NULL && fiscal_devices_used(slice) >= FISCAL_DEVICES_CAP) {
        refuse_device(out, command, &device, FISCAL_REJECT_FULL);
        return;
    }
    if (held == NULL) device.device = (uint8_t)(fiscal_devices_used(slice) + 1u);
    fiscal_emit(out, command, FISCAL_DEVICE_SET, &device, sizeof device);
}

void fiscal_react(const void *const *slices, const ev_t *event, rx_emit_t *out) {
    if (slices == NULL || slices[0] == NULL || slices[1] == NULL || event == NULL || out == NULL) return;
    switch (event->h.type) {
    case FISCAL_PUT_DEVICE: fiscal_react_device(slices[0], event, out); break;
    case FISCAL_PUT_REPORT: fiscal_react_report(slices[0], slices[1], event, out); break;
    default: break;
    }
}
