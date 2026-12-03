#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

static void put_head(sweep_job *job) {
    core_buf_put_str(job->out, key("call token:caller01 "));
    core_buf_put_str(job->out, job->family);
    core_buf_put_char(job->out, '.');
    core_buf_put_str(job->out, job->action);
    core_buf_put_char(job->out, ' ');
}

static bool chosen(const sweep_variant *variant, size_t index) {
    return variant->index == index && variant->change != SWEEP_KEEP;
}

static bool included(const sweep_job *job, const sweep_variant *variant, size_t index) {
    if (chosen(variant, index)) {
        return variant->change == SWEEP_REPLACE;
    }
    return job->args[index].required;
}

static void put_member(sweep_job *job, const sweep_variant *variant, size_t index) {
    core_buf_put_char(job->out, '"');
    core_buf_put_str(job->out, job->args[index].name);
    core_buf_put_str(job->out, key("\":"));
    if (variant->index == index && variant->change == SWEEP_REPLACE) {
        core_buf_put_str(job->out, variant->text);
    } else {
        sweep_put_valid(job->out, job->args[index].schema);
    }
}

void sweep_put_call(sweep_job *job, const sweep_variant *variant) {
    bool first = true;
    size_t index;
    put_head(job);
    core_buf_put_char(job->out, '{');
    for (index = 0; index < job->arg_count; index++) {
        if (included(job, variant, index)) {
            if (!first) {
                core_buf_put_char(job->out, ',');
            }
            first = false;
            put_member(job, variant, index);
        }
    }
    if (variant->extra.len > 0) {
        core_buf_put_str(job->out, first ? key("") : key(","));
        core_buf_put_str(job->out, variant->extra);
    }
    core_buf_put_str(job->out, key("}\n"));
}

void sweep_put_raw(sweep_job *job, const char *arguments) {
    put_head(job);
    core_buf_put_str(job->out, key(arguments));
    core_buf_put_char(job->out, '\n');
}

void sweep_emit_replace(sweep_job *job, size_t index, core_str_t text) {
    sweep_variant variant = {index, SWEEP_REPLACE, text, {NULL, 0}};
    sweep_put_call(job, &variant);
}

void sweep_scratch_reset(sweep_job *job) {
    core_buf_truncate(&job->scratch, 0);
}

void sweep_emit_scratch(sweep_job *job, size_t index) {
    if (core_buf_overflow(&job->scratch)) {
        core_buf_put(job->out, NULL, 1);
        return;
    }
    sweep_emit_replace(job, index, core_buf_str(&job->scratch));
}
