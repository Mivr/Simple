#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { BODY_CAP = RAWFILE_MAX_BODY_BYTES, CHOICE_BYTES = 4 };

static kit_host g_host;
static evlink g_links;
static evlink g_again;
static _Alignas(8) unsigned char g_windows[3 * (uint32_t)KIT_WINDOW_BYTES];
static unsigned char g_valid[BODY_CAP];
static unsigned char g_body[BODY_CAP];
static unsigned char g_written[BODY_CAP];
static uint32_t g_valid_bytes;
static const evplan *g_plan;
static bool g_ready;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void prepare(void) {
    if (g_ready) return;
    require(link_kit_start());
    g_plan = kit_plan(0, &trio_application);
    require(g_plan != NULL);
    require(evlink_kit_open(&g_host, g_plan) == EVLINK_OK);
    require(kit_emit(&g_host, ALPHA, ALPHA_NOTE, 3) == RAWFILE_OK);
    require(kit_emit(&g_host, GAMMA, GAMMA_NOTE, 2) == RAWFILE_OK);
    require(kit_deliver(&g_host, BETA, 2) == RAWFILE_OK);
    require(evlink_kit_open(&g_host, g_plan) == EVLINK_OK);
    g_valid_bytes = evlink_body(&g_host.links, g_valid, BODY_CAP);
    require(g_valid_bytes > 0);
    g_ready = true;
}

static void flip_valid(const uint8_t *data, size_t size) {
    size_t index;
    for (index = 0; index + 3 <= size; index += 3) {
        uint32_t place = (uint32_t)data[index] | ((uint32_t)data[index + 1] << 8);
        g_body[place % g_valid_bytes] ^= data[index + 2];
    }
}

static uint32_t body_of(const uint8_t *data, size_t size) {
    uint32_t bytes = (uint32_t)(size < BODY_CAP ? size : BODY_CAP);
    if ((data[0] & 4u) == 0) {
        memcpy(g_body, data + CHOICE_BYTES, bytes);
        return bytes;
    }
    memcpy(g_body, g_valid, g_valid_bytes);
    flip_valid(data + CHOICE_BYTES, size);
    return g_valid_bytes;
}

static rawfile_record record_of(const uint8_t *data, uint32_t bytes) {
    rawfile_record record;
    uint64_t end = rawfile_synced_end(&g_host.file);
    memset(&record, 0, sizeof record);
    record.type = (data[0] & 2u) != 0 ? RAWFILE_IMPORT : RAWFILE_OPEN;
    record.size = 16u + ((bytes + 7u) & ~7u);
    record.offset = (data[1] & 1u) != 0 ? 64u : end + 8u * data[2];
    record.group = (data[1] & 2u) != 0 ? record.offset : end;
    record.body = g_body;
    record.body_bytes = bytes;
    return record;
}

static void check_applied(const evlink *links, const rawfile_record *record, evlink_rc result) {
    uint16_t target;
    require(result <= EVLINK_IMPORT && result != EVLINK_END && result != EVLINK_ARG);
    require(links->route_count <= EV_MAX_ROUTES);
    if (result != EVLINK_OK || record->type != RAWFILE_OPEN) return;
    require(links->opened && links->starts == 1);
    for (target = 0; target < EV_MAX_SYSTEMS; target++) {
        if (!links->targets[target].known) continue;
        require(links->targets[target].next >= 64 && links->targets[target].next <= record->group);
    }
}

static void check_unchanged(const evlink *links, evlink_rc result) {
    if (result == EVLINK_OK) return;
    require(!links->opened && links->starts == 0 && links->import_state == 0);
    require(links->args.replay ? links->route_count == 0 : links->route_count == 3);
}

static void require_same(const evlink *left, const evlink *right) {
    uint16_t index;
    require(left->route_count == right->route_count && left->starts + 1u == right->starts);
    for (index = 0; index < EV_MAX_SYSTEMS; index++) require(left->targets[index].next == right->targets[index].next);
    for (index = 0; index < left->route_count; index++) {
        require(right->routes[index].known && left->routes[index].since == right->routes[index].since);
    }
}

static void check_dropped(const evlink *links) {
    uint16_t route = EV_MAX_ROUTES;
    uint64_t offset = 0;
    require(evlink_dropped_at(links, &route, &offset));
    require(route < EV_MAX_ROUTES && offset >= 64 && offset < rawfile_synced_end(&g_host.file));
}

static void round_trip(const rawfile_record *record) {
    evlink_args args = {g_plan, &g_host.file, g_windows, KIT_WINDOW_BYTES, false};
    rawfile_record again = *record;
    uint64_t end = rawfile_synced_end(&g_host.file);
    uint32_t bytes;
    evlink_rc began = evlink_begin(&g_links);
    if (began == EVLINK_DROPPED) check_dropped(&g_links);
    if (began != EVLINK_OK) return;
    require(!evlink_dropped_at(&g_links, &(uint16_t){0}, &(uint64_t){0}));
    bytes = evlink_body(&g_links, g_written, BODY_CAP);
    require(bytes > 0);
    require(evlink_init(&g_again, &args));
    g_again.starts = evlink_starts(&g_links) - 1u;
    again.offset = record->group > end ? record->group : end;
    again.group = again.offset;
    again.body = g_written;
    again.body_bytes = bytes;
    require(evlink_apply(&g_again, &again) == EVLINK_OK);
    require(evlink_begin(&g_again) == EVLINK_OK);
    require_same(&g_links, &g_again);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    evlink_args args = {NULL, &g_host.file, g_windows, KIT_WINDOW_BYTES, false};
    rawfile_record record;
    evlink_rc result;
    uint32_t bytes;
    if (size < CHOICE_BYTES) return 0;
    prepare();
    args.plan = g_plan;
    args.replay = (data[0] & 1u) != 0;
    require(evlink_init(&g_links, &args));
    bytes = body_of(data, size - CHOICE_BYTES);
    record = record_of(data, bytes);
    result = evlink_apply(&g_links, &record);
    check_applied(&g_links, &record, result);
    check_unchanged(&g_links, result);
    if (result == EVLINK_OK && !args.replay && record.type == RAWFILE_OPEN) round_trip(&record);
    return 0;
}
