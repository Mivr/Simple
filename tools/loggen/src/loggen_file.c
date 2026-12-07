#include <string.h>

#include "tools/loggen/src/loggen_format.h"

enum { SEED_SALT = 0x6c6f67, LOGGEN_ID_PADDING = 4 };

bool loggen_start(loggen_t *gen, const loggen_config *config) {
    if (gen == NULL || config == NULL || config->variant > LOGGEN_FILL) {
        return false;
    }
    if (config->variant == LOGGEN_NORMAL && (config->days == 0 || config->days > LOGGEN_MAX_DAYS)) {
        return false;
    }
    memset(gen, 0, sizeof *gen);
    gen->config = *config;
    gen->random = loggen_mix(config->seed, SEED_SALT);
    gen->clock = LOGGEN_START_CLOCK;
    gen->committed_clock = LOGGEN_START_CLOCK;
    return true;
}

uint32_t loggen_files_made(const loggen_t *gen) {
    return gen->files;
}

uint32_t loggen_stage_count(void) {
    return loggen_stage_total;
}

const char *loggen_stage_name(uint32_t stage) {
    return stage < loggen_stage_total ? loggen_stages[stage].name : "";
}

static void put_header(const loggen_t *gen, core_buf_t *file) {
    core_buf_put_str(file, core_str_from_cstr("case loggen-"));
    core_buf_put_u64(file, gen->config.seed);
    core_buf_put_str(file, core_str_from_cstr(gen->config.variant == LOGGEN_FILL ? "-fill-" : "-normal-"));
    loggen_put_padded(file, (uint64_t)gen->files + 1u, LOGGEN_ID_PADDING);
    core_buf_put_str(file, core_str_from_cstr("\nat "));
    core_buf_put_u64(file, (uint64_t)gen->committed_clock);
    core_buf_put_char(file, '\n');
}

static bool prepare_unit(loggen_t *gen) {
    if (!gen->unit_ready && !gen->finished) {
        gen->unit_ready = loggen_next_unit(gen);
        gen->finished = !gen->unit_ready;
    }
    return gen->unit_ready;
}

static bool fits(const loggen_t *gen, const core_buf_t *file, uint32_t steps) {
    return steps + gen->unit_steps <= LOGGEN_FILE_STEPS && core_buf_len(file) + core_buf_len(&gen->unit) + LOGGEN_FILE_SLACK < LOGGEN_FILE_BYTES;
}

loggen_rc loggen_next_file(loggen_t *gen, core_buf_t *file) {
    uint32_t steps = 0;
    if (gen == NULL || file == NULL) {
        return LOGGEN_E_ARG;
    }
    if (!prepare_unit(gen)) {
        return LOGGEN_DONE;
    }
    put_header(gen, file);
    while (gen->unit_ready && fits(gen, file, steps)) {
        core_buf_put_str(file, core_buf_str(&gen->unit));
        steps += gen->unit_steps;
        gen->committed_clock = gen->clock;
        gen->unit_ready = false;
        prepare_unit(gen);
    }
    gen->files++;
    return core_buf_overflow(file) ? LOGGEN_E_FULL : LOGGEN_OK;
}
