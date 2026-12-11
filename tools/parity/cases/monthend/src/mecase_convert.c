#include <string.h>

#include "apps/club/app/club_app.h"
#include "tools/convert/front/front_convert.h"
#include "tools/convert/money/money_convert.h"
#include "tools/parity/cases/monthend/mecase_new.h"

enum { SEED_RANDOM = 29, SEED_MODE = 0600, MAPPINGS = 3 };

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

static bool convert_both(parity_new_runner *runner, front_convert *front, money_convert *money) {
    convert_config config;
    convert_mapping mappings[MAPPINGS];
    venue_convert_reset(&runner->seeder.venue);
    front_convert_reset(front, FRONT_CONVERT_SYSTEM);
    mappings[0] = venue_convert_mapping(&runner->seeder.venue);
    money_convert_reset(money);
    mappings[1] = front_convert_mapping(front);
    mappings[2] = money_convert_mapping(money);
    config_of(runner, &config);
    simrng_seed(&runner->seeder.random, SEED_RANDOM);
    config.random = simrng_port(&runner->seeder.random);
    config.mappings = mappings;
    config.mapping_count = MAPPINGS;
    if (config.memory_bytes == 0 || config.memory_bytes > sizeof runner->seeder.memory) {
        return false;
    }
    return convert_run(&runner->seeder.frame, &config, &runner->seeder.report) == CONVERT_OK;
}

bool mecase_new_seed(parity_new_runner *runner, core_str_t log) {
    static front_convert front;
    static money_convert money;
    ports_kfs_t files = runner->files;
    bool converted;
    memset(&runner->seeder.report, 0, sizeof runner->seeder.report);
    (void)files.ops->remove(files.ctx, parity_new_seed_name());
    if (files.ops->replace(files.ctx, parity_new_seed_name(), log.ptr, log.len, SEED_MODE) != PORTS_KFS_OK) {
        return false;
    }
    converted = convert_both(runner, &front, &money);
    return files.ops->remove(files.ctx, parity_new_seed_name()) == PORTS_KFS_OK && converted;
}
