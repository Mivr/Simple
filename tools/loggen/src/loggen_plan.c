#include "tools/loggen/src/loggen_fill.h"

static bool stage_selected(const loggen_t *gen, uint32_t stage) {
    return gen->config.stages == LOGGEN_ALL_STAGES || ((gen->config.stages >> stage) & 1u) != 0;
}

static bool fill_unit(loggen_t *gen) {
    while (gen->position < loggen_stage_total && !stage_selected(gen, gen->position)) {
        gen->position++;
    }
    if (gen->position >= loggen_stage_total) {
        return false;
    }
    loggen_stages[gen->position].unit(gen, gen->item);
    gen->item++;
    if (gen->item >= loggen_stages[gen->position].count) {
        gen->position++;
        gen->item = 0;
    }
    return true;
}

static bool normal_unit(loggen_t *gen) {
    if (gen->position >= gen->config.days) {
        return false;
    }
    loggen_day_units(gen, gen->position);
    gen->position++;
    return true;
}

bool loggen_next_unit(loggen_t *gen) {
    if (!core_buf_init(&gen->unit, gen->unit_room, sizeof gen->unit_room)) {
        return false;
    }
    gen->unit_steps = 0;
    return gen->config.variant == LOGGEN_FILL ? fill_unit(gen) : normal_unit(gen);
}
