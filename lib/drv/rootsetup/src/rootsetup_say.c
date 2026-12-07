#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/rootsetup/rootsetup.h"

static const char *const HOST_RC_NAMES[] = {
    "EVHOST_OK",       "EVHOST_IDLE",     "EVHOST_ARG",        "EVHOST_MEMORY",   "EVHOST_WIRING",
    "EVHOST_LOCKED",   "EVHOST_POISONED", "EVHOST_IO",         "EVHOST_NO_SPACE", "EVHOST_CORRUPT",
    "EVHOST_CATALOG",  "EVHOST_SYSTEMS",  "EVHOST_SEQUENCE",   "EVHOST_LINKS",    "EVHOST_GROUP",
    "EVHOST_OUTLET",   "EVHOST_REFUSALS", "EVHOST_NOT_OPEN",   "EVHOST_NOT_INPUT", "EVHOST_INVALID",
    "EVHOST_FULL",     "EVHOST_LOW_SPACE", "EVHOST_DAMAGED",   "EVHOST_UNSAVED"};

const char *root_host_rc_name(uint32_t result) {
    size_t count = sizeof HOST_RC_NAMES / sizeof HOST_RC_NAMES[0];
    if (result >= count) return "EVHOST_UNKNOWN";
    return HOST_RC_NAMES[result];
}

void root_line_open(const root_crew *crew, core_buf_t *line) {
    if (!core_buf_init(line, crew->memory->line, sizeof crew->memory->line)) {
        *line = (core_buf_t){.data = NULL, .cap = 0, .len = 0, .overflow = true};
        return;
    }
    root_line_put(line, crew->program);
    root_line_put(line, ": ");
}

void root_line_put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

void root_line_say(const root_crew *crew, core_buf_t *line, bool error) {
    root_said said = {.line = core_buf_str(line), .error = error};
    crew->world->say(crew->world->context, &said);
}

int32_t root_fail_on(const root_crew *crew, const char *text, core_str_t detail) {
    core_buf_t line;
    root_line_open(crew, &line);
    root_line_put(&line, text);
    core_buf_put_str(&line, detail);
    root_line_say(crew, &line, true);
    return ROOT_EXIT_FAILED;
}

int32_t root_fail(const root_crew *crew, const char *text) {
    return root_fail_on(crew, text, (core_str_t){NULL, 0});
}

void root_say_lines(const root_crew *crew, core_str_t lines) {
    size_t start = 0;
    for (size_t index = 0; index <= lines.len; index++) {
        if (index < lines.len && lines.ptr[index] != '\n') continue;
        if (index > start) (void)root_fail_on(crew, "", (core_str_t){lines.ptr + start, index - start});
        start = index + 1;
    }
}
