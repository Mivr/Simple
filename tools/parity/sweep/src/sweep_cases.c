#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

void sweep_shape_cases(sweep_job *job) {
    sweep_put_raw(job, "{}");
    sweep_put_raw(job, "{");
    sweep_put_raw(job, "[]");
    sweep_put_raw(job, "null");
}

void sweep_baseline_cases(sweep_job *job) {
    sweep_variant plain = {0, SWEEP_KEEP, {NULL, 0}, {NULL, 0}};
    sweep_variant unknown = {0, SWEEP_KEEP, {NULL, 0}, {"\"zz_unknown\":1", 14}};
    sweep_put_call(job, &plain);
    sweep_put_call(job, &unknown);
}

void sweep_missing_cases(sweep_job *job) {
    size_t index;
    for (index = 0; index < job->arg_count; index++) {
        if (job->args[index].required) {
            sweep_variant variant = {index, SWEEP_OMIT, {NULL, 0}, {NULL, 0}};
            sweep_put_call(job, &variant);
        }
    }
}

typedef struct wrong_kind {
    const char *kind;
    const char *sample;
} wrong_kind;

static const wrong_kind wrong_kinds[] = {
    {"string", "\"x\""}, {"integer", "7"}, {"number", "1.5"}, {"boolean", "true"}, {"null", "null"}, {"array", "[]"}, {"object", "{}"},
};

void sweep_wrong_cases(sweep_job *job) {
    size_t index;
    size_t kind;
    for (index = 0; index < job->arg_count; index++) {
        for (kind = 0; kind < sizeof wrong_kinds / sizeof wrong_kinds[0]; kind++) {
            if (!sweep_accepts(job->args[index].schema, wrong_kinds[kind].kind)) {
                sweep_emit_replace(job, index, key(wrong_kinds[kind].sample));
            }
        }
    }
}

static const char *const text_samples[] = {"\"\"", "\"   \"", "\"\\q\""};

void sweep_text_cases(sweep_job *job) {
    size_t index;
    size_t sample;
    for (index = 0; index < job->arg_count; index++) {
        if (!sweep_type_has(job->args[index].schema, "string")) {
            continue;
        }
        for (sample = 0; sample < sizeof text_samples / sizeof text_samples[0]; sample++) {
            sweep_emit_replace(job, index, key(text_samples[sample]));
        }
    }
}

static void scalar_slot_case(sweep_job *job, size_t index, sweep_slot slot) {
    sweep_scratch_reset(job);
    if (sweep_bound_text(&job->scratch, job->args[index].schema, slot)) {
        sweep_emit_scratch(job, index);
    }
}

static void items_slot_case(sweep_job *job, size_t index, sweep_slot slot) {
    sweep_scratch_reset(job);
    if ((slot == SWEEP_BELOW || slot == SWEEP_ABOVE) && sweep_items_bound_text(&job->scratch, job->args[index].schema, slot)) {
        sweep_emit_scratch(job, index);
    }
}

void sweep_bound_cases(sweep_job *job) {
    size_t index;
    sweep_slot slot;
    for (index = 0; index < job->arg_count; index++) {
        for (slot = SWEEP_BELOW; slot < SWEEP_SLOTS; slot++) {
            scalar_slot_case(job, index, slot);
            items_slot_case(job, index, slot);
        }
    }
}
