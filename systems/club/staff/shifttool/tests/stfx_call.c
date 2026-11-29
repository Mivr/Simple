#include <string.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/jdom/jdom.h"
#include "systems/club/base/hub/hub.h"
#include "systems/club/staff/shifttool/tests/stfx.h"

enum { ARENA_BYTES = 262144 };

static char g_text[STFX_TEXT_CAP];
static core_buf_t g_buffer;
static _Alignas(64) unsigned char g_arena_memory[ARENA_BYTES];

const mcp_tool_t *stfx_tool(const char *tool) {
    size_t at;
    for (at = 0; at < shifttool_toolset.n_tools; at++) {
        if (core_str_eq(shifttool_toolset.tools[at].name, core_str_from_cstr(tool))) return &shifttool_toolset.tools[at];
    }
    return NULL;
}

static bool parse(const char *arguments, core_arena_t *arena, const json_value_t **args) {
    *args = NULL;
    if (arguments == NULL) return true;
    return json_parse(arena, core_str_from_cstr(arguments), NULL, args, NULL) == JSON_OK;
}

const char *stfx_call_ctx(void *ctx, const char *tool, const char *arguments, bool *is_error) {
    const mcp_tool_t *found = stfx_tool(tool);
    const json_value_t *args;
    core_arena_t arena;
    *is_error = false;
    core_buf_init(&g_buffer, g_text, sizeof g_text);
    if (found == NULL || !core_arena_init(&arena, g_arena_memory, sizeof g_arena_memory)) return "(no such tool)";
    if (!parse(arguments, &arena, &args)) return "(arguments are not JSON)";
    if (!found->call(ctx, args, &g_buffer, is_error)) return "(the tool failed)";
    return core_buf_cstr(&g_buffer);
}

const char *stfx_call(const char *tool, const char *arguments, bool *is_error) {
    return stfx_call_ctx(stfx_ctx(), tool, arguments, is_error);
}

size_t stfx_text_len(void) {
    return core_buf_len(&g_buffer);
}

static const shifts_line_t k_velvet[] = {{STFX_BARMAN, 2, -60, 60}, {STFX_HOST, 1, -30, 0}, {STFX_SECURITY, 1, -15, 0}};

static bool scene_people(void) {
    return stfx_person("Alex Example", "alex@example.com") == STFX_ALEX &&
           stfx_person("Sam Sample", "sam@example.com") == STFX_SAM &&
           stfx_person("Kim Sample", "kim@example.com") == STFX_KIM &&
           stfx_person("Jo Placeholder", "jo@example.com") == STFX_JO &&
           stfx_person("Robin Gone", "robin@example.com") == STFX_ROBIN && stfx_remove_person(STFX_ROBIN);
}

static bool scene_positions(void) {
    return stfx_position("barman", 7000) && stfx_position("host", 6500) && stfx_position("security", SHIFTS_NO_PAY) &&
           stfx_position("door", 6000) && stfx_position("dj", 9000);
}

static bool scene_calendar(void) {
    return stfx_series(STFX_VELVET, "Velvet Nights") && stfx_series(STFX_QUIET, "Quiet Sundays") &&
           stfx_event(STFX_FRI, "2026-12-04", 22, 0, 420, "Velvet Friday", STFX_VELVET) &&
           stfx_event(STFX_LOUNGE, "2026-12-04", 23, 0, 240, "Late Lounge", NULL) &&
           stfx_event(STFX_SUN, "2026-12-06", 18, 0, 240, "Quiet Sunday", NULL) &&
           stfx_event(STFX_FRI2, "2026-12-11", 22, 0, 420, "Velvet Friday", STFX_VELVET);
}

bool stfx_scene(void) {
    if (!stfx_open(stfx_local("2026-12-01", 12, 0))) return false;
    if (!scene_people() || !scene_positions() || !scene_calendar()) return false;
    return stfx_defaults(STFX_VELVET, k_velvet, 3);
}
