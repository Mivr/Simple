#ifndef LIB_FMT_MCPWRAP_TESTS_WRAPKIT_H
#define LIB_FMT_MCPWRAP_TESTS_WRAPKIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/fmt/mcpwrap/mcpwrap.h"

enum {
    WRAPKIT_ARENA = 1048576,
    WRAPKIT_TEXT = 32768,
    WRAPKIT_BODY = 262144,
    WRAPKIT_ARGS = 65536,
    WRAPKIT_ID = 512,
    WRAPKIT_REQUEST_MAX = 61440,
    WRAPKIT_ANSWER = 262400
};

typedef enum wrapkit_verdict { WRAPKIT_SAME = 0, WRAPKIT_SAME_BUT_BAD_ID, WRAPKIT_DIFFERENT } wrapkit_verdict;

typedef struct wrapkit_answer {
    bool returned;
    mcp_out_t status;
    core_str_t body;
} wrapkit_answer;

typedef struct wrapkit_scratch {
    core_arena_t arena;
    core_buf_t text;
    core_buf_t body;
    core_buf_t args;
    core_buf_t id_text;
    mcpwrap_out out;
} wrapkit_scratch;

mcp_in_t wrapkit_in(const char *version, const char *method, const char *name, const char *body);
void wrapkit_sizes(size_t arena, size_t text, size_t body);
void wrapkit_section_sizes(void);
const mcp_server_t *wrapkit_oracle(void);
mcpwrap_server *wrapkit_view(void);
void wrapkit_fill_view(mcpwrap_server *view, const mcp_server_t *oracle);
wrapkit_scratch *wrapkit_fresh_scratch(void);
wrapkit_verdict wrapkit_compare(const mcp_in_t *request);
wrapkit_answer wrapkit_one_pass(void);
wrapkit_answer wrapkit_two_pass(void);
mcpwrap_rc wrapkit_routed(void);
unsigned wrapkit_admissions(void);
bool wrapkit_body_is(wrapkit_answer answer, const char *want);
core_str_t wrapkit_bad_id_answer(void);
size_t wrapkit_id_text_length(core_str_t body);

#endif
