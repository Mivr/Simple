#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/people/peopletool/peopletool.h"

enum {
    MAX_CALLS = 64,
    LOG_CAP = 512,
    SIGNAL_CAP = 4,
    TEXT_CAP = 32768,
    TEXT_BUDGET = 24000,
    ARENA_BYTES = 262144,
    SLICE_MEMORY_BYTES = 32768,
    NO_ARGUMENTS = 4,
    QUOTED = 4,
    TEMPLATE = 8,
    MAX_VALUE_BYTES = 1024,
    WRAPPED_BYTES = MAX_VALUE_BYTES + 64,
    PEOPLE_ADD_SELECTOR = 1,
    PEOPLE_REMOVE_SELECTOR = 3
};

static hub_t g_live, g_replayed;
static _Alignas(64) unsigned char g_live_mem[SLICE_MEMORY_BYTES], g_replayed_mem[SLICE_MEMORY_BYTES];
static ev_t g_facts[LOG_CAP], g_signals[SIGNAL_CAP];
static hub_memlog_t g_log;
static hub_sink_t g_sink;
static club_call_t g_caller;
static club_env_t g_env;
static peopletool_ctx_t g_ctx;
static char g_text[TEXT_CAP];
static char g_arena_mem[ARENA_BYTES];
static char g_wrapped[WRAPPED_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static void open_live(void) {
    const club_module_t *modules[1] = {&people_module};
    g_log = (hub_memlog_t){g_facts, LOG_CAP, 0, g_signals, SIGNAL_CAP, 0, 0};
    require(hub_open(&g_live, modules, 1, g_live_mem, sizeof g_live_mem, NULL) == HUB_OK);
    g_sink.hub = &g_live;
    g_sink.out = hub_memlog_out(&g_log);
    g_caller = (club_call_t){1, 0};
    g_env = (club_env_t){hub_slices(&g_live), hub_sink(&g_sink), &g_caller};
    require(peopletool_toolset.bind(&g_ctx, &g_env));
}

static bool starts_with(core_str_t text, const char *prefix) {
    return core_str_starts_with(text, core_str_from_cstr(prefix));
}

static bool is_answer(core_str_t text) {
    static const char *const answers[] = {"Active people: ", "People: ", "Added.\n", "Updated.\n",
                                          "No change.\n", "Removed.\n", "Already removed.\n"};
    size_t i;
    for (i = 0; i < sizeof answers / sizeof answers[0]; i++) {
        if (starts_with(text, answers[i])) return true;
    }
    return false;
}

static void check_text(core_str_t text, bool is_error) {
    bool ends_line = text.len > 0 && text.ptr[text.len - 1] == '\n';
    require(text.len > 0 && text.len <= TEXT_BUDGET);
    if (!is_error) {
        require(ends_line && is_answer(text));
    } else if (starts_with(text, "Refused: ")) {
        require(ends_line);
    } else {
        require(memchr(text.ptr, '\n', text.len) == NULL);
    }
}

static void check_slice(const people_slice_t *s) {
    uint32_t id;
    require(s != NULL && people_count(s) <= PEOPLE_CAP);
    for (id = 1; id <= people_count(s); id++) {
        core_str_t email = people_email(s, id);
        require(people_name_ok(people_name(s, id)));
        if (people_active(s, id) && email.len > 0) require(people_by_email(s, email) == id);
    }
}

static void run_tool(uint8_t selector, const json_value_t *args) {
    core_buf_t text;
    bool is_error = false;
    const mcp_tool_t *tool = &peopletool_toolset.tools[selector & 3u];
    require(core_buf_init(&text, g_text, sizeof g_text));
    require(tool->call(&g_ctx, args, &text, &is_error));
    check_text(core_buf_str(&text), is_error);
    check_slice(hub_slice(&g_live, CLUB_SLICE_PEOPLE));
}

static core_str_t wrap(uint8_t selector, const uint8_t *value, size_t len) {
    static const char *const keys[] = {"\"name\":", "\"email\":", "\"include_removed\":", "\"person\":"};
    static const char *const people[] = {"{\"person\":1,", "{\"person\":2,", "{\"person\":3,", "{\"person\":4,"};
    bool by_person = (selector & 3u) >= 2u && (selector >> 4 & 3u) != 3u;
    bool quoted = (selector & QUOTED) != 0;
    core_buf_t out;
    require(core_buf_init(&out, g_wrapped, sizeof g_wrapped));
    core_buf_put_str(&out, core_str_from_cstr(by_person ? people[selector >> 6 & 3u] : "{"));
    core_buf_put_str(&out, core_str_from_cstr(keys[selector >> 4 & 3u]));
    if (quoted) core_buf_put_char(&out, '"');
    core_buf_put(&out, value, len < MAX_VALUE_BYTES ? len : MAX_VALUE_BYTES);
    if (quoted) core_buf_put_char(&out, '"');
    core_buf_put_char(&out, '}');
    require(!core_buf_overflow(&out));
    return core_buf_str(&out);
}

static void call_tool(uint8_t selector, const uint8_t *json, size_t len) {
    const json_value_t *args = NULL;
    core_arena_t arena;
    core_str_t in = {(const char *)json, len};
    bool templated = (selector & TEMPLATE) != 0;
    require(core_arena_init(&arena, g_arena_mem, sizeof g_arena_mem));
    if (templated) in = wrap(selector, json, len);
    if ((templated || (selector & NO_ARGUMENTS) == 0) && json_parse(&arena, in, NULL, &args, NULL) != JSON_OK) {
        args = NULL;
    }
    run_tool(selector, args);
}

static void seed(void) {
    static const char ana[] = "{\"name\":\"Ana Example\",\"email\":\"ana@example.com\"}";
    static const char old[] = "{\"name\":\"Old Example\",\"email\":\"old@example.com\"}";
    static const char gone[] = "{\"person\":2}";
    call_tool(PEOPLE_ADD_SELECTOR, (const uint8_t *)ana, sizeof ana - 1u);
    call_tool(PEOPLE_ADD_SELECTOR, (const uint8_t *)old, sizeof old - 1u);
    call_tool(PEOPLE_REMOVE_SELECTOR, (const uint8_t *)gone, sizeof gone - 1u);
}

static void check_replay(void) {
    const club_module_t *modules[1] = {&people_module};
    require(hub_open(&g_replayed, modules, 1, g_replayed_mem, sizeof g_replayed_mem, NULL) == HUB_OK);
    require(hub_memlog_replay(&g_replayed, &g_log) == HUB_OK);
    require(memcmp(hub_slice(&g_live, CLUB_SLICE_PEOPLE), hub_slice(&g_replayed, CLUB_SLICE_PEOPLE),
                   sizeof(people_slice_t)) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t at = 0, calls = 0;
    open_live();
    seed();
    while (at < size && calls < MAX_CALLS) {
        const uint8_t *end = memchr(data + at, 0, size - at);
        size_t len = end == NULL ? size - at : (size_t)(end - (data + at));
        if (len > 0) call_tool(data[at], data + at + 1, len - 1u);
        at += len + 1u;
        calls++;
    }
    check_replay();
    return 0;
}
