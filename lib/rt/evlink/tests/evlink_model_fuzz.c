#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evlink/evlink.h"
#include "lib/rt/evlink/tests/link_apps.h"
#include "lib/rt/evlink/tests/link_kit.h"

enum { MAX_OPERATIONS = 16, OPERATIONS = 8 };

typedef enum { FAULT_NONE = 0, FAULT_DUPLICATE, FAULT_SKIP, FAULT_BYTE, FAULT_KIND, FAULT_TIME, FAULTS } fault_kind;

static kit_host g_host;
static kit_host g_replay;
static const evplan *g_plan;
static const evplan *g_replay_plan;
static fault_kind g_fault;
static evlink_delivery g_first;
static evlink_delivery g_second;
static kit_received g_received;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static kit_received received_from(const evlink_delivery *delivery) {
    kit_received received;
    memset(&received, 0, sizeof received);
    require(delivery->record.head.len <= KIT_PAYLOAD_MAX);
    received.target = delivery->target;
    received.kind = delivery->kind;
    received.origin = (rawfile_origin){delivery->record.system, delivery->record.head.seq, delivery->record.offset, 0};
    received.len = delivery->record.head.len;
    received.time_us = delivery->record.head.time_us;
    memcpy(received.payload, delivery->record.payload, received.len);
    return received;
}

static bool second_routed(kit_received *second, uint64_t first_offset) {
    evlink_take(&g_host.links, BETA);
    if (evlink_peek(&g_host.links, BETA, &g_second) == EVLINK_OK) {
        *second = received_from(&g_second);
        return true;
    }
    g_host.links.targets[BETA].next = first_offset;
    g_host.links.targets[BETA].ready = false;
    return false;
}

static fault_kind spoil(kit_received *received, fault_kind wanted) {
    if (wanted == FAULT_BYTE && received->len > 0) {
        received->payload[received->len - 1] ^= 0x10u;
        return FAULT_BYTE;
    }
    if (wanted == FAULT_TIME) {
        received->time_us ^= 1;
        return FAULT_TIME;
    }
    received->kind ^= 1u;
    return FAULT_KIND;
}

static void commit_bad(const kit_received *received, bool twice) {
    kit_group_begin(&g_host);
    require(kit_group_received(&g_host, received));
    if (twice) require(kit_group_received(&g_host, received));
    evlink_take(&g_host.links, BETA);
    require(kit_group_commit(&g_host) == RAWFILE_OK);
}

static void inject(uint8_t choice) {
    fault_kind wanted = (fault_kind)(1 + choice % (FAULTS - 1));
    if (g_fault != FAULT_NONE || evlink_peek(&g_host.links, BETA, &g_first) != EVLINK_OK) return;
    g_received = received_from(&g_first);
    if (wanted == FAULT_SKIP && !second_routed(&g_received, g_first.record.offset)) return;
    if (wanted == FAULT_DUPLICATE || wanted == FAULT_SKIP) {
        commit_bad(&g_received, wanted == FAULT_DUPLICATE);
        g_fault = wanted;
        return;
    }
    g_fault = spoil(&g_received, wanted);
    commit_bad(&g_received, false);
}

static uint32_t count_of(uint8_t operation) {
    return 1u + (uint32_t)((operation >> 3) % 3u);
}

static void run_operation(uint8_t operation) {
    uint32_t chosen = operation % OPERATIONS;
    if (chosen == 0) require(kit_emit(&g_host, ALPHA, ALPHA_NOTE, count_of(operation)) == RAWFILE_OK);
    if (chosen == 1) require(kit_emit(&g_host, GAMMA, GAMMA_NOTE, 1) == RAWFILE_OK);
    if (chosen == 2) require(kit_emit(&g_host, ALPHA, ALPHA_MARK, 1) == RAWFILE_OK);
    if (chosen == 3) require(kit_deliver(&g_host, BETA, count_of(operation)) == RAWFILE_OK);
    if (chosen == 4) require(kit_deliver(&g_host, GAMMA, count_of(operation)) == RAWFILE_OK);
    if (chosen == 5) require(kit_refuse(&g_host, (operation & 8u) != 0 ? BETA : GAMMA, ALPHA + 1) == RAWFILE_OK);
    if (chosen == 6) require(evlink_kit_open(&g_host, g_plan) == EVLINK_OK);
    if (chosen == 7) inject((uint8_t)(operation >> 3));
}

static void check_replay(void) {
    evlink_rc result = link_kit_replay(&g_replay, g_replay_plan);
    uint16_t target;
    if (g_fault != FAULT_NONE) {
        require(result == EVLINK_MISMATCH);
        return;
    }
    require(result == EVLINK_OK);
    for (target = 0; target < 3; target++) require(evlink_pending(&g_replay.links, target) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t index;
    require(link_kit_start());
    if (g_plan == NULL) g_plan = kit_plan(0, &trio_application);
    if (g_replay_plan == NULL) g_replay_plan = kit_plan(1, &trio_application);
    require(g_plan != NULL && g_replay_plan != NULL);
    g_fault = FAULT_NONE;
    require(evlink_kit_open(&g_host, g_plan) == EVLINK_OK);
    for (index = 0; index < size && index < MAX_OPERATIONS; index++) run_operation(data[index]);
    require(evlink_kit_drain(&g_host) == RAWFILE_OK);
    check_replay();
    return 0;
}
