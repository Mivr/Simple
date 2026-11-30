#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/notify/alerttool/tests/atfx.h"

enum { ARENA_BYTES = 65536, TEXT_CAP = 256 };

static const char list_description[] =
    "Lists the notifications the system raised for the team, newest first: an invoice unpaid after its due date, a "
    "payment request past its due date, a card income gap (a night whose card payments exceed the card payments on "
    "its fiscal receipts) and an adapter that keeps failing to reach an outside system. By default only open ones; "
    "give status done or all to see the others, and from_date / to_date (YYYY-MM-DD, the local date on which it was "
    "raised) to narrow the range. Each line gives the notification id to pass to mark_notification_done, whether it "
    "is open or done, what it is about and for which record, its night and amount when they matter, its title and "
    "when it was raised, and for a done one who marked it done, when and the note. At most 24000 bytes per answer; "
    "the rest is fetched with offset. Reads only; changes nothing.";

static const char mark_description[] =
    "Marks one notification done: a person has dealt with it. Give notification_id (from list_notifications) and, "
    "optionally, a note of at most 160 bytes saying what was done. Done is final: it cannot be reopened, and the same "
    "record (that invoice, payment request, night or adapter) never raises a notification of the same kind again. "
    "Marking a done notification again changes nothing and answers Unchanged. The change is immediate and lives only "
    "in this system; it does not pay, fix or send anything.";

static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];

static bool str_is(core_str_t text, const char *expected) {
    return core_str_eq(text, core_str_from_cstr(expected));
}

static bool schema_parses(core_str_t schema, const char *property, const char *limit, uint64_t expected) {
    core_arena_t arena;
    const json_value_t *root = NULL;
    uint64_t value = 0;
    if (!core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return false;
    if (json_parse(&arena, schema, NULL, &root, NULL) != JSON_OK) return false;
    root = json_obj_get(json_obj_get(root, core_str_from_cstr("properties")), core_str_from_cstr(property));
    return json_get_u64(json_obj_get(root, core_str_from_cstr(limit)), &value) && value == expected;
}

static void t_the_toolset_has_two_tools_in_a_fixed_order(ctest_t *t) {
    CHECK(t, strcmp(alerttool_toolset.name, "notifications") == 0);
    CHECK_EQ_U64(t, alerttool_toolset.n_tools, 2);
    CHECK_EQ_U64(t, alerttool_toolset.ctx_bytes, sizeof(alerttool_ctx_t));
    CHECK(t, str_is(alerttool_toolset.tools[0].name, "list_notifications"));
    CHECK(t, str_is(alerttool_toolset.tools[0].title, "List notifications"));
    CHECK_EQ_U64(t, alerttool_toolset.tools[0].flags, MCP_TOOL_READ_ONLY);
    CHECK(t, str_is(alerttool_toolset.tools[1].name, "mark_notification_done"));
    CHECK(t, str_is(alerttool_toolset.tools[1].title, "Mark a notification done"));
    CHECK_EQ_U64(t, alerttool_toolset.tools[1].flags, 6);
}

static void t_descriptions_and_schemas_are_exact(ctest_t *t) {
    CHECK(t, str_is(alerttool_toolset.tools[0].description, list_description));
    CHECK(t, str_is(alerttool_toolset.tools[1].description, mark_description));
    CHECK(t, schema_parses(alerttool_toolset.tools[0].input_schema, "offset", "maximum", NOTIFY_CAP));
    CHECK(t, schema_parses(alerttool_toolset.tools[1].input_schema, "notification_id", "maximum", NOTIFY_CAP));
    CHECK(t, schema_parses(alerttool_toolset.tools[1].input_schema, "notification_id", "minimum", 1));
    CHECK(t, str_is(alerttool_toolset.tools[0].input_schema,
                    "{\"type\":\"object\",\"properties\":{\"status\":{\"type\":\"string\",\"enum\":[\"open\",\"done\","
                    "\"all\"],\"description\":\"open (default), done or all\"},\"from_date\":{\"type\":\"string\","
                    "\"description\":\"YYYY-MM-DD, first local date raised\"},\"to_date\":{\"type\":\"string\","
                    "\"description\":\"YYYY-MM-DD, last local date raised\"},\"offset\":{\"type\":\"integer\","
                    "\"minimum\":0,\"maximum\":2048,\"description\":\"notifications to skip, from a previous "
                    "answer\"}},\"additionalProperties\":false}"));
    CHECK(t, str_is(alerttool_toolset.tools[1].input_schema,
                    "{\"type\":\"object\",\"properties\":{\"notification_id\":{\"type\":\"integer\",\"minimum\":1,"
                    "\"maximum\":2048,\"description\":\"id from list_notifications\"},\"note\":{\"type\":\"string\","
                    "\"description\":\"what was done, at most 160 bytes\"}},\"required\":[\"notification_id\"],"
                    "\"additionalProperties\":false}"));
}

static void t_bind_needs_every_slice_and_a_caller(ctest_t *t) {
    club_env_t env;
    CHECK(t, atfx_open(1796000000));
    CHECK(t, !alerttool_toolset.bind(NULL, NULL));
    CHECK(t, !alerttool_toolset.bind(atfx_ctx(), NULL));
    CHECK(t, atfx_ctx()->alerts == NULL);
    CHECK(t, atfx_bind_without(ATFX_NO_SLICE));
    env = atfx_ctx()->env;
    env.call = NULL;
    CHECK(t, !alerttool_toolset.bind(atfx_ctx(), &env));
    CHECK(t, !atfx_bind_without(NOTIFY_SLICE));
    CHECK(t, atfx_ctx()->notes == NULL && atfx_ctx()->people == NULL && atfx_ctx()->env.call == NULL);
    CHECK(t, !atfx_bind_without(NOTIFY_NOTES_SLICE));
    CHECK(t, atfx_ctx()->alerts == NULL);
    CHECK(t, !atfx_bind_without(CLUB_SLICE_PEOPLE));
    CHECK(t, atfx_ctx()->alerts == NULL);
    CHECK_EQ_STR(t, atfx_error("list_notifications", "{}"), "notifications are not available.\n");
    CHECK(t, atfx_bind_without(ATFX_NO_SLICE));
    CHECK_EQ_STR(t, atfx_ok("list_notifications", "{}"), "0 open notifications.\n");
}

static void t_a_tool_without_text_or_flag_storage_fails(ctest_t *t) {
    char storage[TEXT_CAP];
    core_buf_t text;
    bool is_error = false;
    size_t at;
    CHECK(t, atfx_open(1796000000));
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    for (at = 0; at < alerttool_toolset.n_tools; at++) {
        CHECK(t, !alerttool_toolset.tools[at].call(atfx_ctx(), NULL, NULL, &is_error));
        CHECK(t, !alerttool_toolset.tools[at].call(atfx_ctx(), NULL, &text, NULL));
        CHECK(t, alerttool_toolset.tools[at].call(NULL, NULL, &text, &is_error));
        CHECK(t, is_error);
    }
}

static void t_a_buffer_too_small_for_the_answer_fails(ctest_t *t) {
    char storage[16];
    core_buf_t text;
    bool is_error = false;
    CHECK(t, atfx_open(1796000000));
    CHECK(t, core_buf_init(&text, storage, sizeof storage));
    CHECK(t, !alerttool_toolset.tools[0].call(atfx_ctx(), NULL, &text, &is_error));
}

CTEST_SUITE("alerttool_table",
            {"the_toolset_has_two_tools_in_a_fixed_order", t_the_toolset_has_two_tools_in_a_fixed_order},
            {"descriptions_and_schemas_are_exact", t_descriptions_and_schemas_are_exact},
            {"bind_needs_every_slice_and_a_caller", t_bind_needs_every_slice_and_a_caller},
            {"a_tool_without_text_or_flag_storage_fails", t_a_tool_without_text_or_flag_storage_fails},
            {"a_buffer_too_small_for_the_answer_fails", t_a_buffer_too_small_for_the_answer_fails})
