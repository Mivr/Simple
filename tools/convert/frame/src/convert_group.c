#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "tools/convert/frame/src/convert_internal.h"

enum {
    EVENT_PAYLOAD_AT = RAWFILE_EVENT_HEAD_AT + EV_HEAD_BYTES,
    RECEIVED_PAYLOAD_AT = RAWFILE_RECEIVED_HEAD_AT + EV_HEAD_BYTES
};

static uint32_t place(unsigned char *into, uint32_t cap, const rawfile_event *event, const unsigned char *payload) {
    uint32_t size = rawfile_put_event(into, cap, event);
    uint32_t payload_at = event->origin == NULL ? EVENT_PAYLOAD_AT : RECEIVED_PAYLOAD_AT;
    if (size == 0) return 0;
    if (event->head.len > 0) memcpy(into + payload_at, payload, event->head.len);
    return rawfile_seal(into, size) ? size : 0;
}

static bool routed(const ev_route *route, const convert_item *item) {
    return route->from == item->system && route->from_kind == item->kind;
}

static uint32_t staged_need(const convert *frame, const convert_item *item) {
    const ev_application *application = frame->config.application;
    uint32_t need = 0;
    for (uint16_t index = 0; index < application->route_count; index++) {
        if (routed(&application->routes[index], item)) need += rawfile_event_bytes(RAWFILE_RECEIVED, item->len);
    }
    return need;
}

convert_rc convert_commit(convert *frame) {
    rawfile_rc result;
    if (frame->group_used == 0) return CONVERT_OK;
    result = rawfile_commit(&frame->file, frame->group, frame->group_used, frame->area_bytes);
    frame->report.file = result;
    memset(frame->group, 0, (size_t)frame->group_used + RAWFILE_COMMIT_BYTES);
    frame->group_used = 0;
    if (result != RAWFILE_OK) return convert_fail(frame, CONVERT_FILE);
    frame->report.groups++;
    return CONVERT_OK;
}

static convert_rc deliver_one(convert *frame, const rawfile_record *staged) {
    uint16_t into = (uint16_t)(staged->system - 1u);
    rawfile_event event = {staged->system, &staged->origin, staged->head};
    uint32_t size;
    event.head.seq = frame->next_seq[into];
    size = place(frame->group + frame->group_used, frame->area_bytes - frame->group_used, &event, staged->payload);
    if (size == 0) return convert_fail(frame, CONVERT_FULL);
    frame->group_used += size;
    frame->next_seq[into]++;
    frame->last_time[into] = staged->head.time_us;
    frame->report.deliveries++;
    return CONVERT_OK;
}

static convert_rc write_deliveries(convert *frame) {
    uint32_t position = 0;
    rawfile_record staged;
    while (position < frame->staged_used) {
        convert_rc result;
        if (!rawfile_parse(frame->staged + position, frame->staged_used - position, 0, &staged)) {
            return convert_fail(frame, CONVERT_FILE);
        }
        result = deliver_one(frame, &staged);
        if (result != CONVERT_OK) return result;
        position += staged.size;
    }
    memset(frame->staged, 0, frame->staged_used);
    frame->staged_used = 0;
    return convert_commit(frame);
}

convert_rc convert_close_group(convert *frame) {
    convert_rc result = convert_commit(frame);
    if (result != CONVERT_OK || frame->staged_used == 0) return result;
    return write_deliveries(frame);
}

static bool fits(const convert *frame, uint32_t event_bytes, uint32_t staged_bytes) {
    uint64_t group = (uint64_t)frame->group_used + event_bytes;
    uint64_t staged = (uint64_t)frame->staged_used + staged_bytes;
    return group <= frame->config.group_bytes && staged <= frame->config.group_bytes;
}

static convert_rc make_room(convert *frame, uint32_t event_bytes, uint32_t staged_bytes) {
    convert_rc result;
    if (fits(frame, event_bytes, staged_bytes)) return CONVERT_OK;
    if (!frame->run.splittable || (frame->group_used == 0 && frame->staged_used == 0)) {
        return convert_fail(frame, CONVERT_FULL);
    }
    result = convert_close_group(frame);
    if (result != CONVERT_OK) return result;
    return fits(frame, event_bytes, staged_bytes) ? CONVERT_OK : convert_fail(frame, CONVERT_FULL);
}

static convert_rc check_routes(convert *frame, const convert_item *item) {
    const ev_application *application = frame->config.application;
    for (uint16_t index = 0; index < application->route_count; index++) {
        const ev_route *route = &application->routes[index];
        convert_item target = *item;
        convert_rc result;
        if (!routed(route, item)) continue;
        target.system = route->into;
        target.kind = route->into_kind;
        target.entry = evwire_kind_entry(application, route->into, route->into_kind);
        if (target.entry == NULL) return convert_fail(frame, CONVERT_KIND);
        result = convert_check(frame, &target);
        if (result != CONVERT_OK) return result;
    }
    return CONVERT_OK;
}

static void stage_routes(convert *frame, const convert_item *item, const rawfile_origin *origin) {
    const ev_application *application = frame->config.application;
    for (uint16_t index = 0; index < application->route_count; index++) {
        const ev_route *route = &application->routes[index];
        rawfile_event event = {(uint16_t)(route->into + 1u), origin, {item->len, route->into_kind, 0, 0, 0, 0}};
        if (!routed(route, item)) continue;
        event.head.time_us = item->time;
        frame->staged_used += place(frame->staged + frame->staged_used, frame->area_bytes - frame->staged_used, &event,
                                    item->payload);
    }
}

static ev_head head_of(const convert *frame, const convert_item *item) {
    ev_head head = {item->len, item->kind, 0, frame->next_seq[item->system], item->cause, item->time};
    return head;
}

static convert_rc write_event(convert *frame, const convert_item *item, ev_head *written) {
    rawfile_event event = {(uint16_t)(item->system + 1u), NULL, head_of(frame, item)};
    rawfile_origin origin = {event.system, event.head.seq, rawfile_synced_end(&frame->file) + frame->group_used, 0};
    uint32_t size = place(frame->group + frame->group_used, frame->area_bytes - frame->group_used, &event,
                          item->payload);
    if (size == 0) return convert_fail(frame, CONVERT_FULL);
    frame->group_used += size;
    stage_routes(frame, item, &origin);
    frame->next_seq[item->system]++;
    frame->last_time[item->system] = item->time;
    frame->report.events++;
    if (written != NULL) *written = event.head;
    return CONVERT_OK;
}

convert_rc convert_put(convert *frame, const convert_item *item, ev_head *written) {
    convert_rc result = convert_check(frame, item);
    if (result == CONVERT_OK) result = check_routes(frame, item);
    if (result == CONVERT_OK) {
        result = make_room(frame, rawfile_event_bytes(RAWFILE_EVENT, item->len), staged_need(frame, item));
    }
    if (result != CONVERT_OK) return result;
    return write_event(frame, item, written);
}
