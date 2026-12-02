#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evstep/evstep.h"
#include "lib/rt/evtest/src/evtest_internal.h"

static bool handles(const evtest *bench, uint16_t kind) {
    const evplan_kind *row = evplan_kind_of(&bench->plan, EVTEST_SYSTEM, kind);
    uint16_t count = row == NULL ? 0 : row->handler_count;
    for (uint16_t index = 0; index < count; index++) {
        const evplan_ref *ref = evplan_ref_at(&bench->plan, row->handlers + index);
        if (ref != NULL && ref->instance == bench->instance) return true;
    }
    return false;
}

bool evtest_outside_area(const evtest *bench, const evtest_event *event) {
    uint64_t first = (uint64_t)(uintptr_t)event->payload;
    uint64_t area = (uint64_t)(uintptr_t)bench->config.area;
    if (event->len == 0) return true;
    return first + event->len <= area || first >= area + bench->config.area_bytes;
}

void evtest_drop_outputs(evtest *bench) {
    memset(bench->config.area, 0, bench->output_bytes);
    bench->outputs = 0;
    bench->output_bytes = 0;
    bench->refusal = EV_REFUSED_NONE;
}

evtest_rc evtest_finish(evtest *bench, evstep_rc stepped, const evstep_result *result) {
    if (stepped != EVSTEP_DONE && stepped != EVSTEP_REFUSED) return stepped == EVSTEP_INVALID ? EVTEST_INVALID : EVTEST_ARG;
    bench->next_seq = result->next_seq;
    if (stepped == EVSTEP_REFUSED) {
        bench->refusal = result->reason;
        return EVTEST_REFUSED;
    }
    bench->outputs = result->records;
    bench->output_bytes = result->bytes;
    if (evtest_outputs_hold(bench)) return EVTEST_OK;
    evtest_drop_outputs(bench);
    return EVTEST_OUTPUT;
}

static evstep_engine engine_of(const evtest *bench, const evtest_kit_config *window) {
    evstep_engine engine = {.plan = &bench->plan, .scratch = bench->config.scratch,
                            .scratch_bytes = bench->config.scratch_bytes, .check_states = true,
                            .blobs = window == NULL ? NULL : window->blobs,
                            .blob_context = window == NULL ? NULL : window->blob_context};
    return engine;
}

static evtest_rc call_handler(evtest *bench, const evtest_event *event, const evtest_kit_config *window,
                              evstep_result *result) {
    static const unsigned char none[EV_ALIGN] = {0};
    evstep_engine engine = engine_of(bench, window);
    evstep_call_args call = {.system = EVTEST_SYSTEM, .instance = bench->instance,
                             .head = evtest_head_of(event, bench->next_seq),
                             .payload = event->payload == NULL ? none : event->payload};
    evstep_area area = {.bytes = bench->config.area, .used = 0, .cap = bench->config.area_bytes};
    evstep_rc stepped = evstep_call(&engine, &call, &area, result);
    if (stepped == EVSTEP_NO_ROOM) return EVTEST_MEMORY;
    return evtest_finish(bench, stepped, result);
}

evtest_rc evtest_deliver_through(evtest *bench, const evtest_event *event, const evtest_kit_config *window,
                                 evstep_result *result) {
    evtest_rc checked;
    memset(result, 0, sizeof *result);
    checked = evtest_check_event(bench, event);
    if (checked != EVTEST_OK) return checked;
    if (!handles(bench, event->kind)) return EVTEST_NOT_HANDLED;
    if (!evtest_outside_area(bench, event) || !evtest_seq_has_room(bench)) return EVTEST_ARG;
    evtest_drop_outputs(bench);
    return call_handler(bench, event, window, result);
}

evtest_rc evtest_deliver(evtest *bench, const evtest_event *event) {
    evstep_result result;
    return evtest_deliver_through(bench, event, NULL, &result);
}
