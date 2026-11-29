#ifndef PEOPLETOOL_TESTS_PTFX_H
#define PEOPLETOOL_TESTS_PTFX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/people/peopletool/peopletool.h"

typedef enum { PTFX_LIST = 0, PTFX_ADD = 1, PTFX_UPDATE = 2, PTFX_REMOVE = 3 } ptfx_tool_t;

enum { PTFX_TEXT_CAP = 32768, PTFX_TEXT_BUDGET = 24000 };

bool ptfx_open(void);
bool ptfx_open_module(const club_module_t *module);
bool ptfx_open_without_log_room(void);

const mcp_tool_t *ptfx_tool(ptfx_tool_t tool);
bool ptfx_call(ptfx_tool_t tool, const char *args_json, bool *is_error);
bool ptfx_call_ctx(ptfx_tool_t tool, void *ctx, const char *args_json, bool *is_error);
const char *ptfx_text(void);
size_t ptfx_text_len(void);

uint32_t ptfx_seed(const char *name, const char *email);
bool ptfx_seed_removed(const char *name, const char *email);
void ptfx_forget_facts(void);

size_t ptfx_n_facts(void);
bool ptfx_fact_is_text(size_t i, uint16_t type, uint32_t person, const char *text);
bool ptfx_fact_is_ref(size_t i, uint16_t type, uint32_t person);
bool ptfx_fact_is_rejected(size_t i, uint8_t reason, uint32_t person, uint32_t holder);

const people_slice_t *ptfx_slice(void);
peopletool_ctx_t *ptfx_ctx(void);
#endif
