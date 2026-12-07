#ifndef LIB_MOD_MCPSERVE_REPLY_TESTS_REPLY_MENU_H
#define LIB_MOD_MCPSERVE_REPLY_TESTS_REPLY_MENU_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/mcp/mcp.h"
#include "lib/mod/endpoints/catalog/endpoints_catalog.h"

enum { MENU_TOOLS = 4, MENU_FAMILIES = 3, MENU_ACTIONS = 4, MENU_ARGS_ROOM = 70000, MENU_ANSWER_ROOM = 263000 };

enum { MENU_ORACLE_REFUSE = 0, MENU_ORACLE_ADMIT = 1, MENU_ORACLE_FAIL = 2 };

enum { MENU_TALLY_ADD = 0, MENU_TALLY_SHOW = 1, MENU_KIOSK_PING = 2, MENU_FAR_AWAY = 3 };

typedef struct menu_tool_row {
    const char *name;
    const char *title;
    const char *description;
    const char *schema;
    call_address address;
    uint16_t row;
    uint8_t annotations;
    uint8_t reserved;
} menu_tool_row;

typedef struct menu_action_row {
    const char *family;
    const char *name;
    const char *tool;
} menu_action_row;

typedef struct menu_oracle_mode {
    uint8_t admit;
    uint8_t is_error;
    uint8_t reserved[6];
    const char *text;
} menu_oracle_mode;

void reply_menu_reset(endpoints_state *table);
endpoints_text reply_menu_put(endpoints_state *table, const char *text, uint32_t bytes);
void reply_menu_server(endpoints_state *table, const char *service_email, uint8_t has_directory);
void reply_menu_tool(endpoints_state *table, uint16_t slot, const menu_tool_row *row);
void reply_menu_family(endpoints_state *table, uint16_t slot, uint16_t order, const char *name);
void reply_menu_action(endpoints_state *table, uint16_t slot, const menu_action_row *row);
void reply_menu_endpoint(endpoints_state *table, uint16_t row, const char *path, uint8_t verbs);
void reply_menu_default(endpoints_state *table);
const menu_tool_row *reply_menu_tool_of(uint16_t slot);

const mcp_server_t *reply_menu_oracle(void);
uint32_t reply_menu_oracle_answer(const mcp_in_t *request, const menu_oracle_mode *mode, char *answer, uint32_t room);

#endif
