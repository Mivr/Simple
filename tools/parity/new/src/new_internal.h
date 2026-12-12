#ifndef TOOLS_PARITY_NEW_SRC_NEW_INTERNAL_H
#define TOOLS_PARITY_NEW_SRC_NEW_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/parity/new/parity_new.h"

typedef enum { NEW_ASK_CALL = 1, NEW_ASK_TOOLS_LIST = 2, NEW_ASK_INITIALIZE = 3 } new_ask_kind;

typedef struct new_ask {
    new_ask_kind kind;
    uint8_t credential;
    core_str_t who;
    core_str_t name;
    core_str_t arguments;
} new_ask;

bool new_token(core_str_t name, core_str_t *token);
core_str_t new_issuer_host(void);
core_str_t new_keys_path(void);

parity_new_rc new_start(parity_new_runner *runner, int64_t now);
parity_new_rc new_start_on(parity_new_runner *runner, const root_config *root, int64_t now);
parity_new_rc new_restart(parity_new_runner *runner);
parity_new_rc new_stop(parity_new_runner *runner);
parity_new_rc new_move_clock(parity_new_runner *runner, int64_t now);
parity_new_rc new_settle_chasing(parity_new_runner *runner);
parity_new_rc new_settle(parity_new_runner *runner);
parity_new_rc new_ticks(parity_new_runner *runner, uint32_t ticks);

parity_new_rc new_queue_answer(parity_new_runner *runner, const case_step *step);
parity_new_rc new_serve_keys(parity_new_runner *runner);
void new_outside_clear(parity_new_runner *runner);
const char *new_outside_credentials(parity_new_runner *runner);
bool new_outside_answer(parity_new_runner *runner, const case_step *step, uint32_t step_index);
hostsim_serve_fn new_outside_server(void);
hostsim_place new_outside_blobs(const parity_new_runner *runner, const root_config *root);
void new_crash_clear(parity_new_runner *runner);
void new_crash_arm_now(parity_new_runner *runner);
void new_crash_served(parity_new_runner *runner, const parity_outside_call *call);
void new_crash_before_stop(parity_new_runner *runner);
void new_count_answers(parity_new_runner *runner);

parity_new_rc new_ask_server(parity_new_runner *runner, const new_ask *ask, bool *is_error);
bool new_resolve_tool(core_str_t tool, core_str_t *family, core_str_t *action);
bool new_with_action(core_str_t action, core_str_t arguments, core_buf_t *out);

#endif
