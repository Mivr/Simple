#include <string.h>

#include "systems/club/notify/alerttool/src/alerttool_internal.h"

_Static_assert(NOTIFY_CAP == 2048, "the schemas, the offset error and the full warning say 2048");
_Static_assert(NOTIFY_NOTE_MAX == 160, "the description, the schema and the note error say 160 bytes");
_Static_assert(ALERTTOOL_TEXT_BUDGET == 24000, "list_notifications says at most 24000 bytes per answer");
_Static_assert(ALERTTOOL_NOT_SHOWN_RESERVE < ALERTTOOL_TEXT_BUDGET, "the reserve leaves room for lines");
_Static_assert(ALERTTOOL_PAGE_LINES > 0, "a page holds at least one id");

static const char list_description[] =
    "Lists the notifications the system raised for the team, newest first: an invoice unpaid after its due date, a "
    "payment request past its due date, a card income gap (a night whose card payments exceed the card payments on "
    "its fiscal receipts) and an adapter that keeps failing to reach an outside system. By default only open ones; "
    "give status done or all to see the others, and from_date / to_date (YYYY-MM-DD, the local date on which it was "
    "raised) to narrow the range. Each line gives the notification id to pass to mark_notification_done, whether it "
    "is open or done, what it is about and for which record, its night and amount when they matter, its title and "
    "when it was raised, and for a done one who marked it done, when and the note. At most 24000 bytes per answer; "
    "the rest is fetched with offset. Reads only; changes nothing.";

static const char list_schema[] =
    "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"done\",\"all\"],"
    "\"description\":\"open (default), done or all\"},\"from_date\":{\"type\":\"string\",\"description\":"
    "\"YYYY-MM-DD, first local date raised\"},\"to_date\":{\"type\":\"string\",\"description\":\"YYYY-MM-DD, last "
    "local date raised\"},\"offset\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":2048,\"description\":"
    "\"notifications to skip, from a previous answer\"}},\"additionalProperties\":false}";

static const char mark_description[] =
    "Marks one notification done: a person has dealt with it. Give notification_id (from list_notifications) and, "
    "optionally, a note of at most 160 bytes saying what was done. Done is final: it cannot be reopened, and the same "
    "record (that invoice, payment request, night or adapter) never raises a notification of the same kind again. "
    "Marking a done notification again changes nothing and answers Unchanged. The change is immediate and lives only "
    "in this system; it does not pay, fix or send anything.";

static const char mark_schema[] =
    "{\"type\":\"object\",\"properties\":{\"notification_id\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":2048,"
    "\"description\":\"id from list_notifications\"},\"note\":{\"type\":\"string\",\"description\":\"what was done, "
    "at most 160 bytes\"}},\"required\":[\"notification_id\"],\"additionalProperties\":false}";

static const mcp_tool_t alerttool_tools[] = {
    {{"list_notifications", 18}, {"List notifications", 18}, {list_description, sizeof list_description - 1u},
     {list_schema, sizeof list_schema - 1u}, alerttool_list_notifications, MCP_TOOL_READ_ONLY},
    {{"mark_notification_done", 22}, {"Mark a notification done", 24},
     {mark_description, sizeof mark_description - 1u}, {mark_schema, sizeof mark_schema - 1u},
     alerttool_mark_notification_done, MCP_TOOL_DESTRUCTIVE | MCP_TOOL_IDEMPOTENT},
};

alerttool_ctx_t *alerttool_bound(void *ctx) {
    alerttool_ctx_t *bound = ctx;
    if (bound == NULL || bound->alerts == NULL || bound->notes == NULL) return NULL;
    if (bound->people == NULL || bound->env.call == NULL) return NULL;
    return bound;
}

void alerttool_put_not_available(core_buf_t *text) {
    alerttool_put_line(text, "notifications are not available.");
}

static bool alerttool_bind(void *ctx, const club_env_t *env) {
    alerttool_ctx_t *bound = ctx;
    if (bound == NULL) return false;
    memset(bound, 0, sizeof *bound);
    if (env == NULL || env->call == NULL) return false;
    bound->alerts = club_slice(env, NOTIFY_SLICE);
    bound->notes = club_slice(env, NOTIFY_NOTES_SLICE);
    bound->people = club_slice(env, CLUB_SLICE_PEOPLE);
    bound->env = *env;
    if (alerttool_bound(bound) != NULL) return true;
    memset(bound, 0, sizeof *bound);
    return false;
}

const club_toolset_t alerttool_toolset = {
    "notifications", alerttool_tools, sizeof alerttool_tools / sizeof alerttool_tools[0], sizeof(alerttool_ctx_t),
    alerttool_bind,
};
