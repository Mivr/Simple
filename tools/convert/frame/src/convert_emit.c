#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

static bool scope_writable(uint16_t kind) {
    uint16_t scope = (uint16_t)(kind / EV_SCOPE_KINDS);
    return (scope >= EV_SCOPE_FIRST_SUBSYSTEM && scope <= EV_SCOPE_LAST_SUBSYSTEM) || scope == EV_SCOPE_FOREIGN;
}

static convert_rc item_of(convert *frame, const convert_event *event, convert_item *item) {
    const ev_application *application = frame->config.application;
    frame->report.system = event->system;
    frame->report.kind = event->kind;
    if (event->payload == NULL && event->len > 0) return CONVERT_ARG;
    if (event->system >= application->system_count || !scope_writable(event->kind)) return CONVERT_KIND;
    memset(item, 0, sizeof *item);
    item->system = event->system;
    item->kind = event->kind;
    item->entry = evwire_kind_entry(application, event->system, event->kind);
    item->payload = event->payload;
    item->len = event->len;
    return item->entry == NULL ? CONVERT_KIND : CONVERT_OK;
}

static convert_rc ensure_call(convert *frame, uint16_t system) {
    unsigned char payload[CONVERT_CALL_BYTES];
    convert_item item;
    ev_head written;
    convert_rc result;
    if (!frame->run.called || frame->run.call_seq[system] != 0) return CONVERT_OK;
    if (frame->call_kind[system] == EV_NO_KIND) return CONVERT_NO_CALL_KIND;
    convert_store(payload, frame->run.call.person, 4);
    convert_store(payload + 4, frame->run.call.toolset, 2);
    convert_store(payload + 6, frame->run.call.tool, 2);
    item = (convert_item){system, frame->call_kind[system], NULL, payload, CONVERT_CALL_BYTES, frame->run.call_time, 0};
    item.entry = evwire_kind_entry(frame->config.application, system, item.kind);
    if (item.entry == NULL) return CONVERT_CALL_ENTRY;
    result = convert_put(frame, &item, &written);
    if (result == CONVERT_OK) frame->run.call_seq[system] = written.seq;
    return result;
}

static convert_rc event_time(convert *frame, const convert_event *event, int64_t *time) {
    if (event->time == CONVERT_TIME_EXACT) {
        *time = event->when;
        return CONVERT_OK;
    }
    if (event->time == CONVERT_TIME_WHEN) return convert_time_of(frame, event->when, time);
    if (event->time != CONVERT_TIME_RULES) return CONVERT_ARG;
    *time = frame->run.called ? frame->run.call_time : frame->last_time[event->system];
    return CONVERT_OK;
}

convert_rc convert_emit(convert *frame, const convert_event *event, ev_head *written) {
    convert_item item;
    convert_rc result;
    if (frame == NULL) return CONVERT_ARG;
    if (frame->failure != CONVERT_OK) return frame->failure;
    if (event == NULL || !frame->run.open) return convert_fail(frame, CONVERT_ARG);
    result = item_of(frame, event, &item);
    if (result == CONVERT_OK) result = ensure_call(frame, item.system);
    if (result == CONVERT_OK) result = event_time(frame, event, &item.time);
    if (result == CONVERT_OK) {
        item.cause = frame->run.called ? frame->run.call_seq[item.system] : 0;
        result = convert_put(frame, &item, written);
    }
    return result == CONVERT_OK ? CONVERT_OK : convert_fail(frame, result);
}
