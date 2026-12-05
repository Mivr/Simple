#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

static const int64_t WALL_SECONDS_MOST = 9223372036853;
static const int64_t MICROSECONDS_PER_SECOND = 1000000;
static const int64_t MICROSECONDS_PER_MILLISECOND = 1000;
static const uint16_t MILLISECONDS_MOST = 999;

int64_t evhost_wall_stamp(const evhost *host) {
    ports_wall_time_t now = {.sec = 0, .ms = 0};
    const ports_wall_t *wall = &host->config.wall;
    if (wall->ops->now_utc(wall->ctx, &now) != PORTS_WALL_OK) return INT64_MIN;
    if (now.sec > WALL_SECONDS_MOST || now.sec < -WALL_SECONDS_MOST || now.ms > MILLISECONDS_MOST) return INT64_MIN;
    return now.sec * MICROSECONDS_PER_SECOND + (int64_t)now.ms * MICROSECONDS_PER_MILLISECOND;
}

void evhost_group_start(evhost_group *group, evhost *host) {
    memset(group, 0, sizeof *group);
    group->host = host;
    group->area.bytes = host->area;
    group->area.used = 0;
    group->area.cap = host->group_limit;
    group->base = rawfile_synced_end(&host->file);
    group->refused_system = EVHOST_NONE;
}

static uint32_t step_room(const evplan *plan, uint16_t system, uint16_t kind, bool routed) {
    uint32_t step_bytes = evplan_step_bytes(plan, system);
    uint64_t bound = evplan_step_bound(plan, system, kind, routed);
    if (bound == 0 || bound > step_bytes || step_bytes - bound < EV_STEP_REFUSAL_BYTES) return step_bytes;
    return (uint32_t)bound + EV_STEP_REFUSAL_BYTES;
}

bool evhost_group_fits(const evhost_group *group, uint16_t system, uint16_t kind, bool routed) {
    uint64_t room = (uint64_t)group->area.cap - group->area.used;
    return room >= step_room(&group->host->plan, system, kind, routed);
}

static uint32_t mix(uint32_t digest, uint32_t value) {
    uint32_t pair[2] = {digest, value};
    return rawfile_crc32c(pair, sizeof pair);
}

static uint32_t load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | (uint32_t)bytes[1] << 8 | (uint32_t)bytes[2] << 16 | (uint32_t)bytes[3] << 24;
}

bool evhost_trail(const unsigned char *bytes, uint32_t from, uint32_t upto, uint32_t *digest) {
    uint32_t position = from;
    while (position < upto) {
        uint32_t size;
        if (upto - position < RAWFILE_FRAME_BYTES) return false;
        size = load32(bytes + position + sizeof(uint32_t));
        if (size < RAWFILE_FRAME_BYTES || size % EVHOST_ALIGN != 0 || size > upto - position) return false;
        *digest = mix(*digest, rawfile_crc32c(bytes + position, size));
        position += size;
    }
    return true;
}

static evstep_engine engine_of(const evhost *host) {
    evstep_engine engine = {.plan = &host->plan,
                            .scratch = host->config.scratch,
                            .scratch_bytes = host->config.scratch_bytes,
                            .check_states = host->config.check_states,
                            .blobs = host->blobs,
                            .blob_context = host->blob_context};
    return engine;
}

evhost_rc evhost_group_step(evhost_group *group, const evstep_input *input, evhost_rc failure) {
    evhost *host = group->host;
    evstep_engine engine = engine_of(host);
    evstep_result result;
    uint32_t start = group->area.used;
    evstep_rc outcome = evstep_run(&engine, input, &group->area, &result);
    if (outcome != EVSTEP_DONE && outcome != EVSTEP_REFUSED) return failure;
    host->next_seq[input->system] = result.next_seq;
    group->steps++;
    group->records += result.records;
    if (host->config.check_states && !evhost_trail(host->area, start, group->area.used, &group->trail)) {
        return EVHOST_DAMAGED;
    }
    if (outcome == EVSTEP_REFUSED) {
        group->refused++;
        group->refused_system = input->system;
    }
    return EVHOST_OK;
}
