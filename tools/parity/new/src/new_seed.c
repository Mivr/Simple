#include <string.h>

#include "apps/club/app/club_app.h"
#include "tools/parity/new/src/new_internal.h"

enum { SEED_RANDOM = 29 };

static ports_kfs_err_t move_file(void *context, core_str_t source, core_str_t target) {
    parity_new_runner *runner = context;
    ports_kfs_t files = runner->files;
    unsigned char *chunk = runner->seeder.chunk;
    uint64_t offset = 0;
    size_t length = 0;
    ports_kfs_err_t result;
    do {
        result = files.ops->read_at(files.ctx, source, offset, chunk, PARITY_NEW_MOVE_BYTES, &length);
        if (result == PORTS_KFS_OK) {
            result = files.ops->append_sync(files.ctx, target, chunk, length);
        }
        offset += length;
    } while (result == PORTS_KFS_OK && length == PARITY_NEW_MOVE_BYTES);
    return result == PORTS_KFS_OK ? files.ops->remove(files.ctx, source) : result;
}

static void config_of(parity_new_runner *runner, convert_config *config) {
    memset(config, 0, sizeof *config);
    config->application = club_host.application;
    config->old_files = runner->files;
    config->old_name = parity_new_seed_name();
    config->files = runner->files;
    config->name = parity_new_file_name();
    config->mover = (convert_mover){move_file, runner};
    config->group_bytes = club_host.group_bytes;
    config->window_bytes = club_host.window_bytes;
    config->tables = club_host.tables;
    config->scratch = club_host.scratch;
    config->scratch_bytes = club_host.scratch_bytes;
    config->memory = runner->seeder.memory;
    config->memory_bytes = convert_memory_bytes(config);
}

static parity_new_rc convert_filtered(parity_new_runner *runner) {
    convert_config config;
    convert_mapping mapping;
    venue_convert_reset(&runner->seeder.venue);
    mapping = venue_convert_mapping(&runner->seeder.venue);
    config_of(runner, &config);
    simrng_seed(&runner->seeder.random, SEED_RANDOM);
    config.random = simrng_port(&runner->seeder.random);
    config.mappings = &mapping;
    config.mapping_count = 1;
    if (config.memory_bytes == 0 || config.memory_bytes > sizeof runner->seeder.memory) {
        return PARITY_NEW_E_SEED;
    }
    return convert_run(&runner->seeder.frame, &config, &runner->seeder.report) == CONVERT_OK ? PARITY_NEW_OK
                                                                                            : PARITY_NEW_E_SEED;
}

parity_new_rc parity_new_seed(parity_new_runner *runner, ports_kfs_t old_files, core_str_t old_name) {
    ports_kfs_t files;
    parity_new_rc result;
    if (runner == NULL || runner->files.ops == NULL || old_files.ops == NULL) {
        return PARITY_NEW_E_ARG;
    }
    files = runner->files;
    memset(&runner->seeder.report, 0, sizeof runner->seeder.report);
    if (!parity_new_drop_listed(runner, old_files, old_name)) {
        (void)files.ops->remove(files.ctx, parity_new_seed_name());
        return PARITY_NEW_E_SEED;
    }
    result = convert_filtered(runner);
    return files.ops->remove(files.ctx, parity_new_seed_name()) == PORTS_KFS_OK ? result : PARITY_NEW_E_SEED;
}
