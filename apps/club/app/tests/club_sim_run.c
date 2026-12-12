#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/app/tests/club_sim.h"

enum { STATES = 512, SELECTORS = 128 };

typedef struct sim_states {
    uint32_t digests[STATES];
    uint32_t count;
    bool overflow;
} sim_states;

static const char FILE_NAME[] = "events.raw";

hostsim club_sim_host;
walk_kit_file club_sim_clean;
walk_kit_file club_sim_walked;
static sim_states live_states;
static sim_states replay_states;

bool club_sim_fresh(const root_config *config) {
    hostsim_config given = {.root = config};
    if (!club_disk_ready(&given) || !hostsim_init(&club_sim_host, &given) || hostsim_serve_keys(&club_sim_host) != 1) return false;
    return club_sim_again();
}

bool club_sim_again(void) {
    return hostsim_start(&club_sim_host) == HOSTSIM_RUNNING && hostsim_quiesce(&club_sim_host) == HOSTSIM_RUNNING;
}

bool club_sim_stopped(void) {
    return hostsim_stop(&club_sim_host) == ROOT_EXIT_OK;
}

bool club_sim_die_at(uint64_t point) {
    simfs_fault_t fault = {.kind = SIMFS_FAULT_DIE, .arg = point};
    return club_disk_fault(&fault);
}

bool club_sim_walk(walk_kit_file *file) {
    rawfile_rc result;
    walk_kit_clear(file);
    result = hostsim_records(&club_sim_host, walk_kit_keep, file);
    if (result == RAWFILE_MISSING) return true;
    return result == RAWFILE_OK && !file->overflow;
}

bool club_sim_walk_left(walk_kit_file *file) {
    if (hostsim_running(&club_sim_host) && !club_sim_stopped()) return false;
    (void)club_disk_revive();
    return club_sim_walk(file);
}

uint64_t club_sim_points(void) {
    return club_disk_steps();
}

uint64_t club_sim_syncs(void) {
    return club_disk_fsyncs();
}

static void keep_digest(sim_states *states, const void *bytes, uint32_t size) {
    if (states->count >= STATES) {
        states->overflow = true;
        return;
    }
    states->digests[states->count] = rawfile_crc32c(bytes, size);
    states->count++;
}

static void digest_states(sim_states *states, bool replayed) {
    uint16_t systems = club_sim_host.config.root->host->application->system_count;
    memset(states, 0, sizeof *states);
    for (uint16_t system = 0; system < systems; system++) {
        for (uint16_t selector = 0; selector < SELECTORS; selector++) {
            uint32_t size = 0;
            const void *bytes = replayed ? evreplay_state(&club_sim_host.replay, system, selector, &size)
                                         : evhost_state(&club_sim_host.memory.host, system, selector, &size);
            if (bytes == NULL) break;
            keep_digest(states, bytes, size);
        }
    }
}

static bool states_equal(void) {
    if (live_states.overflow || replay_states.overflow || live_states.count != replay_states.count) return false;
    if (live_states.count == 0) return false;
    return memcmp(live_states.digests, replay_states.digests, live_states.count * sizeof live_states.digests[0]) == 0;
}

static evreplay_rc fold(evreplay_report *report) {
    const evhost_config *hosting = club_sim_host.config.root->host;
    evreplay_config config = {.application = hosting->application,
                              .files = club_sim_host.config.data,
                              .file_name = {FILE_NAME, sizeof FILE_NAME - 1u},
                              .guard = &club_sim_host.guard,
                              .tables = hosting->tables,
                              .memory = hosting->memory.bytes,
                              .memory_bytes = hosting->memory.size,
                              .scratch = hosting->scratch,
                              .scratch_bytes = hosting->scratch_bytes,
                              .group_bytes = hosting->group_bytes,
                              .window_bytes = hosting->window_bytes,
                              .fold_only = true};
    club_sim_host.guard.poisoned = false;
    return evreplay_run(&club_sim_host.replay, &config, report);
}

bool club_sim_recovered(void) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    if (!club_sim_again()) return false;
    digest_states(&live_states, false);
    if (!club_sim_stopped() || fold(&report) != EVREPLAY_SAME) return false;
    digest_states(&replay_states, true);
    return states_equal();
}

uint64_t club_sim_steps_verified(uint64_t from, uint64_t end) {
    evreplay_report report;
    memset(&report, 0, sizeof report);
    if (hostsim_replay_between(&club_sim_host, from, end, &report) != EVREPLAY_SAME) return 0;
    return report.steps;
}
