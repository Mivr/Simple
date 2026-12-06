#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "apps/demo/exit/tests/exit_check.h"
#include "apps/demo/exit/tests/exit_crash.h"
#include "apps/demo/exit/variant/variant.h"
#include "systems/demo_tally/counts/catalog/counts_catalog.h"

enum { FILE_COPY_BYTES = 256 * 1024, OFFSET_SHIFT = 8 };

typedef struct refusal {
    evhost_rc result;
    evlink_rc links;
    bool dropped;
    uint16_t route;
    uint64_t offset;
    bool open;
    bool file_unchanged;
    bool steps_unchanged;
    uint32_t delivered;
} refusal;

static unsigned char before[FILE_COPY_BYTES];
static unsigned char after[FILE_COPY_BYTES];
static uint64_t before_size;
static exit_states hosted;
static exit_states folded;
static const ev_application *const removed = &variant_without_roll_route_consumed_application;

static uint16_t roll_route(void) {
    for (uint16_t route = 0; route < demo_application.route_count; route++) {
        const ev_route *declared = &demo_application.routes[route];
        if (declared->from == DEMO_TALLY && declared->from_kind == COUNTS_ROLL_PRESENT) return route;
    }
    return EVHOST_NONE;
}

static bool received_by_kiosk(uint32_t count, const exit_record *origin) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        bool from_origin = record->origin.system == origin->system && record->origin.seq == origin->seq;
        if (record->type == RAWFILE_RECEIVED && record->system == DEMO_KIOSK && from_origin) return true;
    }
    return false;
}

static uint32_t first_undelivered_roll(uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        bool roll = record->type == RAWFILE_EVENT && record->system == DEMO_TALLY && record->kind == COUNTS_ROLL_PRESENT;
        if (roll && !received_by_kiosk(count, record)) return index;
    }
    return EXIT_NOT_FOUND;
}

static bool continues_step(const exit_record *record, const exit_record *start) {
    return record->type == RAWFILE_EVENT && record->system == start->system && record->group == start->group &&
           record->cause != 0;
}

static uint64_t unrouted_records(uint32_t count) {
    uint64_t unrouted = 0;
    for (uint32_t index = 0; index < count; index++) {
        const exit_record *record = &exit_records[index];
        if (record->type != RAWFILE_RECEIVED || record->system != DEMO_KIOSK || record->kind != DESK_ROLL_PRESENT) continue;
        unrouted++;
        for (uint32_t next = index + 1u; next < count && continues_step(&exit_records[next], record); next++) unrouted++;
    }
    return unrouted;
}

static bool file_unchanged(void) {
    uint64_t size = 0;
    if (!exit_file_read(after, sizeof after, &size)) return false;
    return size == before_size && memcmp(before, after, (size_t)size) == 0;
}

static void leave_roll_present_pending(ctest_t *test) {
    CHECK_EQ_I64(test, exit_clean_run(), EVHOST_IDLE);
    evhost_close(&exit_host);
    exit_process_died();
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    evhost_close(&exit_host);
    exit_process_died();
}

static void open_removed(refusal *seen) {
    static evhost_report report;
    uint64_t steps = simfs_steps(&exit_fs);
    uint32_t delivered = exit_outlet.count;
    memset(seen, 0, sizeof *seen);
    (void)exit_file_read(before, sizeof before, &before_size);
    seen->result = exit_open_app(removed, &report);
    seen->links = report.links;
    seen->dropped = evlink_dropped_at(&exit_host.links, &seen->route, &seen->offset);
    seen->open = evhost_is_open(&exit_host);
    seen->file_unchanged = file_unchanged();
    seen->steps_unchanged = simfs_steps(&exit_fs) == steps;
    seen->delivered = exit_outlet.count - delivered;
}

static uint32_t refusal_wrong(const refusal *seen, uint64_t pending_at) {
    uint32_t wrong = 0;
    wrong |= seen->result != EVHOST_LINKS || seen->links != EVLINK_DROPPED ? 1u : 0u;
    wrong |= !seen->dropped || seen->route != roll_route() || seen->offset != pending_at ? 2u : 0u;
    wrong |= seen->open || seen->delivered != 0 ? 4u : 0u;
    wrong |= !seen->file_unchanged || !seen->steps_unchanged ? 8u : 0u;
    return wrong;
}

static refusal seen;

static uint64_t pending_roll_offset(ctest_t *test) {
    exit_link_check links;
    uint32_t count = exit_walk();
    uint32_t pending = first_undelivered_roll(count);
    CHECK(test, pending != EXIT_NOT_FOUND);
    exit_check_links(count, &demo_application, &links);
    CHECK_EQ_U64(test, links.pending, 1);
    return pending == EXIT_NOT_FOUND ? 0 : exit_records[pending].offset;
}

static void t_removed_route_with_pending_records_is_refused(ctest_t *test) {
    evreplay_report report;
    uint64_t pending_at;
    leave_roll_present_pending(test);
    pending_at = pending_roll_offset(test);
    open_removed(&seen);
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 0);
    CHECK(test, exit_lock_free());
    open_removed(&seen);
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 0);
    CHECK_EQ_I64(test, exit_replay(removed, false, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, unrouted_records(exit_walk()));
    CHECK(test, report.unrouted > 0);
    CHECK_EQ_U64(test, report.pending, 1);
}

static void t_removed_route_with_records_delivered_opens(ctest_t *test) {
    evreplay_report report;
    leave_roll_present_pending(test);
    CHECK_EQ_I64(test, exit_open_app(&demo_application, NULL), EVHOST_OK);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    evhost_close(&exit_host);
    exit_process_died();
    CHECK_EQ_U64(test, first_undelivered_roll(exit_walk()), EXIT_NOT_FOUND);
    CHECK_EQ_I64(test, exit_open_app(removed, NULL), EVHOST_OK);
    CHECK(test, exit_host_states(&exit_host, &hosted));
    exit_fold(exit_walk(), &folded);
    CHECK_EQ_U64(test, exit_states_differ(&hosted, &folded), 0);
    CHECK_EQ_I64(test, exit_run_idle(NULL), EVHOST_IDLE);
    evhost_close(&exit_host);
    CHECK_EQ_I64(test, exit_replay(removed, false, &report), EVREPLAY_SAME);
    CHECK_EQ_U64(test, report.unrouted, unrouted_records(exit_walk()));
    CHECK(test, report.unrouted > 0);
    CHECK_EQ_U64(test, report.pending, 0);
    CHECK(test, exit_replay_states(exit_replayed(), &hosted));
    exit_fold(exit_walk(), &folded);
    CHECK_EQ_U64(test, exit_states_differ(&hosted, &folded), 0);
}

static void t_removed_route_check_changed_file_is_caught(ctest_t *test) {
    uint64_t pending_at;
    leave_roll_present_pending(test);
    pending_at = pending_roll_offset(test);
    open_removed(&seen);
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 0);
    before[before_size - 1u] = (unsigned char)(before[before_size - 1u] ^ 0x01u);
    CHECK(test, exit_file_write(before, before_size));
    before[before_size - 1u] = (unsigned char)(before[before_size - 1u] ^ 0x01u);
    seen.file_unchanged = file_unchanged();
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 8);
}

static void t_removed_route_check_wrong_offset_is_caught(ctest_t *test) {
    uint64_t pending_at;
    leave_roll_present_pending(test);
    pending_at = pending_roll_offset(test);
    open_removed(&seen);
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 0);
    seen.offset += OFFSET_SHIFT;
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 2);
    seen.offset -= OFFSET_SHIFT;
    seen.delivered = 1;
    CHECK_EQ_U64(test, refusal_wrong(&seen, pending_at), 4);
}

CTEST_SUITE("removed_route_pending",
            {"removed_route_with_pending_records_is_refused", t_removed_route_with_pending_records_is_refused},
            {"removed_route_with_records_delivered_opens", t_removed_route_with_records_delivered_opens},
            {"removed_route_check_changed_file_is_caught", t_removed_route_check_changed_file_is_caught},
            {"removed_route_check_wrong_offset_is_caught", t_removed_route_check_wrong_offset_is_caught})
