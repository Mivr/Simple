#ifndef TOOLS_PARITY_OLD_SRC_OLD_INTERNAL_H
#define TOOLS_PARITY_OLD_SRC_OLD_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "tools/parity/old/parity_old.h"

typedef enum old_ask_kind { OLD_ASK_CALL = 1, OLD_ASK_TOOLS_LIST = 2, OLD_ASK_INITIALIZE = 3 } old_ask_kind;

typedef struct old_ask {
    old_ask_kind kind;
    uint8_t credential;
    core_str_t who;
    core_str_t name;
    core_str_t arguments;
} old_ask;

bool old_next_line(core_str_t *rest, core_str_t *line);
bool old_split_word(core_str_t line, core_str_t *head, core_str_t *tail);
bool old_token(core_str_t name, core_str_t *token);
core_str_t old_setting(const char *key);
core_str_t old_issuer_host(void);
core_str_t old_jwks(void);
bool old_credentials_text(core_buf_t *out);

app_https_t old_transport(parity_old_runner *runner);
void old_queue_answer(parity_old_runner *runner, uint32_t step_index);

parity_old_rc old_start(parity_old_runner *runner, int64_t now);
parity_old_rc old_restart(parity_old_runner *runner);
void old_move_clock(parity_old_runner *runner, int64_t now);
int64_t old_now(parity_old_runner *runner);
parity_old_rc old_settle(parity_old_runner *runner);
parity_old_rc old_tick(parity_old_runner *runner, bool advance);

parity_old_rc old_ask_server(parity_old_runner *runner, const old_ask *ask, bool *is_error);
bool old_resolve_tool(const app_t *app, core_str_t tool, core_str_t *family, core_str_t *action);
bool old_with_action(core_str_t action, core_str_t arguments, core_buf_t *out);

parity_old_rc old_write_file(ports_kfs_t files, const char *name, core_str_t bytes);
parity_old_rc old_write_rows(parity_old_runner *runner, ports_kfs_t rows);

#endif
