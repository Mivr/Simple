#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit_check.h"

enum { LINK_SYSTEMS = 2 };

typedef struct routed_record {
    uint32_t index;
    uint16_t kind;
} routed_record;

static routed_record routed_list[EXIT_RECORDS];

static bool refusal_for(const exit_record *record, uint16_t target) {
    ev_step_refused refused;
    if (record->type != RAWFILE_EVENT || record->kind != EV_KIND_STEP_REFUSED || record->system == target) return false;
    memcpy(&refused, record->payload, sizeof refused);
    return refused.origin_system == (uint16_t)(target + 1u);
}

static bool routed_into(const exit_record *record, const ev_application *application, uint16_t target, uint16_t *kind) {
    if (refusal_for(record, target)) {
        *kind = EV_KIND_STEP_REFUSED;
        return true;
    }
    if (record->type != RAWFILE_EVENT) return false;
    for (uint16_t route = 0; route < application->route_count; route++) {
        const ev_route *declared = &application->routes[route];
        if (declared->into != target || declared->from != record->system || declared->from_kind != record->kind) continue;
        *kind = declared->into_kind;
        return true;
    }
    return false;
}

static bool received_matches(const exit_record *received, const routed_record *routed) {
    const exit_record *origin = &exit_records[routed->index];
    uint32_t copied = origin->len < EXIT_PAYLOAD_COPY ? origin->len : EXIT_PAYLOAD_COPY;
    if (received->origin.system != origin->system || received->origin.seq != origin->seq) return false;
    if (received->origin.offset != origin->offset || received->kind != routed->kind) return false;
    if (received->len != origin->len || received->time_us != origin->time_us) return false;
    if (origin->group >= received->group) return false;
    return memcmp(received->payload, origin->payload, copied) == 0;
}

static void check_target(uint32_t count, const ev_application *application, uint16_t target, exit_link_check *check) {
    uint32_t routed = 0;
    uint32_t taken = 0;
    for (uint32_t index = 0; index < count; index++) {
        uint16_t kind = EV_NO_KIND;
        if (routed_into(&exit_records[index], application, target, &kind)) routed_list[routed++] = (routed_record){index, kind};
    }
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type != RAWFILE_RECEIVED || record->system != target) continue;
        check->received++;
        if (taken >= routed || !received_matches(record, &routed_list[taken])) check->mismatched++;
        taken++;
    }
    check->routed += routed;
    if (routed > taken) check->pending += routed - taken;
}

static uint32_t received_by_route(uint32_t count, const ev_route *route) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        uint32_t origin;
        if (record->type != RAWFILE_RECEIVED || record->system != route->into || record->kind != route->into_kind) continue;
        origin = exit_find(count, record->origin.system, record->origin.seq);
        if (origin != EXIT_NOT_FOUND && exit_records[origin].system == route->from &&
            exit_records[origin].kind == route->from_kind) {
            found++;
        }
    }
    return found;
}

static uint32_t emitted_by_route(uint32_t count, const ev_route *route) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type == RAWFILE_EVENT && record->system == route->from && record->kind == route->from_kind) found++;
    }
    return found;
}

void exit_check_links(uint32_t count, const ev_application *application, exit_link_check *check) {
    memset(check, 0, sizeof *check);
    for (uint16_t target = 0; target < LINK_SYSTEMS; target++) check_target(count, application, target, check);
    for (uint16_t route = 0; route < application->route_count; route++) {
        if (emitted_by_route(count, &application->routes[route]) != received_by_route(count, &application->routes[route])) {
            check->route_counts_off++;
        }
    }
}

static void check_answer_stamp(uint32_t count, const exit_record *record, exit_stamp_check *check) {
    desk_answer answer = exit_answer_payload(record);
    uint32_t root;
    if (record->kind != DESK_ANSWER || record->type != RAWFILE_EVENT) return;
    if (answer.outcome < DESK_OUTCOME_ADDED || answer.outcome > DESK_OUTCOME_UNKNOWN) return;
    check->answers_checked++;
    root = exit_root_ask(count, DEMO_KIOSK, record->seq);
    if (root == EXIT_NOT_FOUND || exit_records[root].time_us != record->time_us) check->answer_stamp_mismatches++;
}

static void check_input_stamp(uint32_t count, const exit_record *record, exit_stamp_check *check) {
    uint32_t origin;
    if (record->type != RAWFILE_RECEIVED) return;
    check->routed_steps++;
    origin = exit_find(count, record->origin.system, record->origin.seq);
    if (origin == EXIT_NOT_FOUND || exit_records[origin].time_us != record->time_us) check->stamp_mismatches++;
}

static void note_kiosk_input(const exit_record *record, int64_t *latest, exit_stamp_check *check) {
    if (record->system != DEMO_KIOSK || record->cause != 0) return;
    if (record->time_us < *latest) check->kiosk_stamp_drops++;
    if (record->time_us > *latest) *latest = record->time_us;
}

static bool in_stream(const exit_record *record) {
    bool stepped = record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
    return stepped && record->system < LINK_SYSTEMS;
}

void exit_check_stamps(uint32_t count, exit_stamp_check *check) {
    int64_t input_time[LINK_SYSTEMS] = {0, 0};
    int64_t kiosk_latest = INT64_MIN;
    memset(check, 0, sizeof *check);
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (!in_stream(record)) continue;
        if (record->cause == 0) {
            input_time[record->system] = record->time_us;
            check_input_stamp(count, record, check);
        } else if (record->time_us != input_time[record->system]) {
            check->stamp_mismatches++;
        }
        check_answer_stamp(count, record, check);
        note_kiosk_input(record, &kiosk_latest, check);
    }
}
