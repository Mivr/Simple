#ifndef TOOLS_PARITY_SWEEP_SWEEP_H
#define TOOLS_PARITY_SWEEP_SWEEP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jdom/jdom.h"

enum { SWEEP_CASE_BYTES = 262144, SWEEP_CLOCK = 1760000000, SWEEP_ARENA_BYTES = 4194304 };

typedef enum sweep_rc {
    SWEEP_OK = 0,
    SWEEP_E_ARG,
    SWEEP_E_LIST,
    SWEEP_E_INDEX,
    SWEEP_E_FULL
} sweep_rc;

typedef struct sweep_list_t {
    const json_value_t *tools;
    size_t tool_count;
} sweep_list_t;

sweep_rc sweep_load(sweep_list_t *list, core_arena_t *arena, core_str_t tools_list);
size_t sweep_action_count(const sweep_list_t *list);
sweep_rc sweep_case_name(const sweep_list_t *list, size_t index, core_buf_t *name);
sweep_rc sweep_write_case(const sweep_list_t *list, size_t index, core_buf_t *out);
const char *sweep_rc_text(sweep_rc result);

#endif
