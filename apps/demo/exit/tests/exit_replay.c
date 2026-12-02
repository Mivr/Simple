#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/demo/exit/tests/exit.h"

enum { REPLAY_MEMORY_BYTES = 512 * 1024, REPLAY_KINDS = 32, REPLAY_REFS = 32, REPLAY_INSTANCES = 8,
       REPLAY_SCRATCH_BYTES = 64 };

static evreplay replay;
static rawfile_guard replay_guard;
static _Alignas(8) unsigned char replay_memory[REPLAY_MEMORY_BYTES];
static _Alignas(8) unsigned char replay_scratch[REPLAY_SCRATCH_BYTES];
static evplan_kind replay_kinds[REPLAY_KINDS];
static evplan_ref replay_refs[REPLAY_REFS];
static evplan_instance replay_instances[REPLAY_INSTANCES];

evreplay_rc exit_replay(const ev_application *application, bool fold_only, evreplay_report *report) {
    evreplay_config config;
    memset(&config, 0, sizeof config);
    replay_guard.poisoned = false;
    config.application = application;
    config.files = simfs_port(&exit_fs);
    config.file_name = exit_file_name();
    config.guard = &replay_guard;
    config.tables = (evplan_tables){replay_kinds, REPLAY_KINDS, replay_refs, REPLAY_REFS, replay_instances,
                                    REPLAY_INSTANCES};
    config.memory = replay_memory;
    config.memory_bytes = sizeof replay_memory;
    config.scratch = replay_scratch;
    config.scratch_bytes = sizeof replay_scratch;
    config.group_bytes = EXIT_GROUP_BYTES;
    config.window_bytes = EXIT_WINDOW_BYTES;
    config.fold_only = fold_only;
    return evreplay_run(&replay, &config, report);
}

evreplay *exit_replayed(void) {
    return &replay;
}
