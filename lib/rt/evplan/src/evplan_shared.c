#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evplan/src/evplan_internal.h"

typedef struct evplan_span {
    uintptr_t start;
    uintptr_t end;
} evplan_span;

typedef struct evplan_holder {
    evplan_seat seat;
    uint16_t number;
    evplan_span span;
} evplan_holder;

static void make_span(const void *start, size_t bytes, evplan_span *span) {
    span->start = (uintptr_t)start;
    span->end = span->start + bytes;
    if (span->end < span->start) span->end = UINTPTR_MAX;
}

static bool span_of(const evplan_seat *seat, evplan_span *span) {
    const ev_instance *instance = seat->instance;
    if (instance == NULL || instance->state == NULL || instance->state_bytes == 0) return false;
    make_span(instance->state, instance->state_bytes, span);
    return true;
}

static bool initial_span_of(const evplan_seat *seat, evplan_span *span) {
    const ev_instance *instance = seat->instance;
    if (instance == NULL || instance->initial == NULL || instance->state_bytes == 0) return false;
    make_span(instance->initial, instance->state_bytes, span);
    return true;
}

static uint64_t overlap(const evplan_span *left, const evplan_span *right) {
    uintptr_t start = left->start > right->start ? left->start : right->start;
    uintptr_t end = left->end < right->end ? left->end : right->end;
    return end > start ? (uint64_t)(end - start) : 0;
}

typedef struct evplan_clash {
    const evplan_holder *later;
    const evplan_holder *earlier;
    uint64_t bytes;
    uint64_t limit;
} evplan_clash;

static void report_overlap(evwire_report *report, const evplan_clash *clash) {
    const evplan_holder *later = clash->later;
    const evplan_holder *earlier = clash->earlier;
    evplan_fault fault;
    evplan_fault_clear(&fault);
    fault.system = later->seat.place.system;
    fault.subsystem = later->seat.place.subsystem;
    fault.instance = later->seat.place.instance;
    fault.kind = earlier->seat.place.system;
    fault.other = earlier->number;
    fault.bytes = clash->bytes;
    fault.limit = clash->limit;
    evplan_report(report, EVWIRE_OK, &fault);
}

static bool clashes_before(const ev_application *application, const evplan_holder *later, evwire_report *report) {
    evplan_holder earlier;
    for (uint16_t system = 0; system <= later->seat.place.system; system++) {
        for (earlier.number = 0; evplan_seat_at(application, system, earlier.number, &earlier.seat); earlier.number++) {
            uint64_t bytes;
            if (system == later->seat.place.system && earlier.number == later->number) break;
            bytes = span_of(&earlier.seat, &earlier.span) ? overlap(&earlier.span, &later->span) : 0;
            if (bytes == 0) continue;
            const evplan_clash clash = {later, &earlier, bytes, 0};
            report_overlap(report, &clash);
            return true;
        }
    }
    return false;
}

static bool initial_clashes(const ev_application *application, const evplan_holder *later, evwire_report *report) {
    evplan_holder owner;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        for (owner.number = 0; evplan_seat_at(application, system, owner.number, &owner.seat); owner.number++) {
            uint64_t bytes = span_of(&owner.seat, &owner.span) ? overlap(&owner.span, &later->span) : 0;
            if (bytes == 0) continue;
            const evplan_clash clash = {later, &owner, bytes, 1};
            report_overlap(report, &clash);
            return true;
        }
    }
    return false;
}

static evplan_rc states_shared(const ev_application *application, evwire_report *report) {
    evplan_holder later;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        for (later.number = 0; evplan_seat_at(application, system, later.number, &later.seat); later.number++) {
            if (!span_of(&later.seat, &later.span)) continue;
            if (clashes_before(application, &later, report)) return EVPLAN_STATE_SHARED;
        }
    }
    return EVPLAN_OK;
}

static evplan_rc initials_shared(const ev_application *application, evwire_report *report) {
    evplan_holder reader;
    for (uint16_t system = 0; system < EV_MAX_SYSTEMS; system++) {
        for (reader.number = 0; evplan_seat_at(application, system, reader.number, &reader.seat); reader.number++) {
            if (!initial_span_of(&reader.seat, &reader.span)) continue;
            if (initial_clashes(application, &reader, report)) return EVPLAN_STATE_SHARED;
        }
    }
    return EVPLAN_OK;
}

evplan_rc evplan_state_shared(const ev_application *application, evwire_report *report) {
    if (states_shared(application, report) != EVPLAN_OK) return EVPLAN_STATE_SHARED;
    return initials_shared(application, report);
}
