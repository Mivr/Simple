#ifndef TOOLS_PARITY_SWEEP_SRC_SWEEP_INTERNAL_H
#define TOOLS_PARITY_SWEEP_SRC_SWEEP_INTERNAL_H

#include "tools/parity/sweep/sweep.h"

enum { SWEEP_ARGS_MAX = 32, SWEEP_SCRATCH_BYTES = 8192, SWEEP_LETTERS_MAX = 4096 };

typedef enum sweep_slot { SWEEP_BELOW = 0, SWEEP_LOW, SWEEP_HIGH, SWEEP_ABOVE, SWEEP_SLOTS } sweep_slot;

typedef enum sweep_change { SWEEP_KEEP = 0, SWEEP_OMIT, SWEEP_REPLACE } sweep_change;

typedef struct sweep_arg {
    core_str_t name;
    const json_value_t *schema;
    bool required;
} sweep_arg;

typedef struct sweep_job {
    core_buf_t *out;
    core_buf_t scratch;
    char scratch_room[SWEEP_SCRATCH_BYTES];
    core_str_t family;
    core_str_t action;
    sweep_arg args[SWEEP_ARGS_MAX];
    size_t arg_count;
} sweep_job;

typedef struct sweep_variant {
    size_t index;
    sweep_change change;
    core_str_t text;
    core_str_t extra;
} sweep_variant;

sweep_job *sweep_job_shared(void);
sweep_rc sweep_job_open(sweep_job *job, const sweep_list_t *list, size_t index, core_buf_t *out);
const json_value_t *sweep_tool_at(const sweep_list_t *list, size_t position);
const json_value_t *sweep_properties_of(const json_value_t *tool);
const json_value_t *sweep_actions_of(const json_value_t *tool);

bool sweep_type_has(const json_value_t *schema, const char *name);
core_str_t sweep_type_main(const json_value_t *schema);
bool sweep_accepts(const json_value_t *schema, const char *kind);
bool sweep_scalar(const json_value_t *schema);

void sweep_put_valid(core_buf_t *out, const json_value_t *schema);
void sweep_put_letters(core_buf_t *out, uint64_t count);
void sweep_put_signed(core_buf_t *out, int64_t value);
void sweep_put_items(core_buf_t *out, const json_value_t *schema, uint64_t count);

void sweep_put_call(sweep_job *job, const sweep_variant *variant);
void sweep_put_raw(sweep_job *job, const char *arguments);
void sweep_emit_replace(sweep_job *job, size_t index, core_str_t text);
void sweep_emit_scratch(sweep_job *job, size_t index);
void sweep_scratch_reset(sweep_job *job);

bool sweep_bound_text(core_buf_t *out, const json_value_t *schema, sweep_slot slot);
bool sweep_items_bound_text(core_buf_t *out, const json_value_t *schema, sweep_slot slot);
bool sweep_number_slot(core_buf_t *out, const json_value_t *schema, sweep_slot slot);
bool sweep_count_slot(const json_value_t *schema, const char *const *keys, sweep_slot slot, uint64_t *count);

void sweep_shape_cases(sweep_job *job);
void sweep_baseline_cases(sweep_job *job);
void sweep_missing_cases(sweep_job *job);
void sweep_wrong_cases(sweep_job *job);
void sweep_text_cases(sweep_job *job);
void sweep_bound_cases(sweep_job *job);

#endif
