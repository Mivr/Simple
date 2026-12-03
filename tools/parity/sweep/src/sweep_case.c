#include "tools/parity/sweep/src/sweep_internal.h"

static core_str_t key(const char *text) {
    return core_str_from_cstr(text);
}

static void put_header(const sweep_job *job) {
    core_buf_put_str(job->out, key("case sweep-"));
    core_buf_put_str(job->out, job->family);
    core_buf_put_char(job->out, '-');
    core_buf_put_str(job->out, job->action);
    core_buf_put_str(job->out, key("\nat "));
    core_buf_put_u64(job->out, SWEEP_CLOCK);
    core_buf_put_char(job->out, '\n');
}

sweep_rc sweep_write_case(const sweep_list_t *list, size_t index, core_buf_t *out) {
    sweep_job *job = sweep_job_shared();
    sweep_rc result;
    if (out == NULL) {
        return SWEEP_E_ARG;
    }
    result = sweep_job_open(job, list, index, out);
    if (result != SWEEP_OK) {
        return result;
    }
    put_header(job);
    sweep_shape_cases(job);
    sweep_baseline_cases(job);
    sweep_missing_cases(job);
    sweep_wrong_cases(job);
    sweep_text_cases(job);
    sweep_bound_cases(job);
    return core_buf_overflow(out) ? SWEEP_E_FULL : SWEEP_OK;
}
