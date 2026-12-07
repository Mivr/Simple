#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_NOTIFY_ASK_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_ASK_NOTIFY_ASK_H

#include <stdint.h>

#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/front/notify/catalog/notify_catalog.h"

enum { NOTIFY_ASK_ARENA_BYTES = 262144, NOTIFY_ASK_TEXT_BYTES = 4096 };

enum { NOTIFY_ASK_LIST = 0, NOTIFY_ASK_MARK = 1, NOTIFY_ASK_TOOLS = 2 };

enum { NOTIFY_ASK_TABLE_SLOT = MCP_SCOPE, NOTIFY_ASK_NO_LOWER_DAY = 0, NOTIFY_ASK_NO_UPPER_DAY = INT32_MAX };

typedef struct notify_ask_scratch {
    _Alignas(16) unsigned char arena[NOTIFY_ASK_ARENA_BYTES];
    char text[NOTIFY_ASK_TEXT_BYTES];
} notify_ask_scratch;

_Static_assert(sizeof(notify_ask_scratch) == 266240, "the ask scratch is 266,240 bytes");
_Static_assert(NOTIFY_ASK_TEXT_BYTES <= NOTIFY_ANSWERED_TEXT_MAX, "the reader's text fits the answer's tail");
_Static_assert(NOTIFY_CAP == 2048, "the offset and notification_id texts say 2048");
_Static_assert(NOTIFY_NOTE_MAX == 160, "the note text says 160 bytes");

extern const ev_module notify_ask_module;

#endif
