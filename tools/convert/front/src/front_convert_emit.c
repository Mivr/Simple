#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "tools/convert/front/src/front_convert_internal.h"

bool front_convert_zero(const unsigned char *bytes, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

convert_rc front_convert_stop(const front_convert *front, convert *frame, const front_convert_fault *fault) {
    frame->report.system = front->system;
    frame->report.kind = fault->kind;
    frame->report.field = fault->field;
    frame->report.in_tail = fault->in_tail;
    frame->report.value = fault->value;
    return CONVERT_MAPPING;
}

convert_rc front_convert_emit(front_convert *front, convert *frame, const front_convert_out *out) {
    convert_event event = {front->system, out->kind, out->bytes, front->payload, out->time, out->when};
    ev_head written;
    return convert_emit(frame, &event, &written);
}
