#include "systems/money/money/forecast/tests/forecast_direct.h"

#include <string.h>

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t length) {
    direct_sink *sink = out->host;
    uint32_t index = sink->reserves++;
    if (index >= DIRECT_RECORDS || length > DIRECT_RECORD_BYTES) return NULL;
    sink->kinds[index] = kind;
    sink->lengths[index] = length;
    return sink->bytes[index];
}

static void direct_commit(ev_out *out) {
    direct_sink *sink = out->host;
    sink->commits++;
}

void forecast_direct_put(const money_forecast_put *put, const forecast_nights *nights, int64_t time_us, direct_sink *sink) {
    ev_view_read reads[1] = {{.state = nights, .bytes = sizeof(forecast_nights)}};
    ev_view view = {.reads = reads, .read_count = 1};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = sink};
    ev_head head = {.len = sizeof *put, .kind = MONEY_FORECAST_PUT, .seq = 1, .time_us = time_us};
    memset(sink, 0, sizeof *sink);
    forecast_module.handlers[0].handle(&view, &head, (const unsigned char *)put, &out);
}
