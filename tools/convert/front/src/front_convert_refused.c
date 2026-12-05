#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/front/src/front_convert_internal.h"

static uint8_t request_of(uint16_t command) {
    if (command == OLD_NOTIFY_MARK_DONE) return NOTIFY_REQUEST_MARK_DONE;
    return command == OLD_NOTIFY_PUT_NOTE ? NOTIFY_REQUEST_PUT_NOTE : 0;
}

static const char *fault_of(const old_notify_rejected_t *old, uint64_t *value) {
    *value = old->command;
    if (request_of(old->command) == 0) return "command";
    *value = old->reserved;
    return old->reserved != 0 ? "reserved" : NULL;
}

convert_rc front_convert_refused(front_convert *front, const convert_old *record, convert *frame) {
    old_notify_rejected_t old;
    notify_refused event;
    front_convert_fault fault = {NOTIFY_REFUSED, NULL, 0, false};
    front_convert_out out = {NOTIFY_REFUSED, sizeof event, CONVERT_TIME_RULES, 0};
    memcpy(&old, record->payload, sizeof old);
    fault.field = fault_of(&old, &fault.value);
    if (fault.field != NULL) return front_convert_stop(front, frame, &fault);
    memset(&event, 0, sizeof event);
    event.notification = old.notification;
    event.request = request_of(old.command);
    event.reason = old.reason;
    memcpy(front->payload, &event, sizeof event);
    return front_convert_emit(front, frame, &out);
}
