#include "lib/io/httpsx/src/internal.h"

static const char k_retry_after[] = "retry-after";

static bool is_retry_after(core_str_t name)
{
    return core_str_eq(name, (core_str_t){k_retry_after, sizeof k_retry_after - 1u});
}

static uint32_t delta_seconds(core_str_t value)
{
    uint32_t seconds = 0;
    if (value.len == 0u) {
        return 0;
    }
    for (size_t at = 0; at < value.len; at++) {
        char digit = value.ptr[at];
        if (digit < '0' || digit > '9') {
            return 0;
        }
        seconds = seconds * 10u + (uint32_t) (digit - '0');
        if (seconds > HTTPSX_RETRY_AFTER_MAX_S) {
            return 0;
        }
    }
    return seconds;
}

void httpsx_retry_after_take(httpsx_obj_t *obj, core_str_t name, core_str_t value)
{
    if (!is_retry_after(name)) {
        return;
    }
    if (obj->retry_after_lines < UINT16_MAX) {
        obj->retry_after_lines++;
    }
    obj->retry_after_s = delta_seconds(value);
}

uint32_t httpsx_retry_after_s(const httpsx_obj_t *obj)
{
    return obj->retry_after_lines == 1u ? obj->retry_after_s : 0u;
}
