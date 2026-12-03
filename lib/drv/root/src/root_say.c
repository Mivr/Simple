#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/root/src/root_internal.h"

static const char *const HOST_RC_NAMES[] = {
    "EVHOST_OK",       "EVHOST_IDLE",     "EVHOST_ARG",        "EVHOST_MEMORY",   "EVHOST_WIRING",
    "EVHOST_LOCKED",   "EVHOST_POISONED", "EVHOST_IO",         "EVHOST_NO_SPACE", "EVHOST_CORRUPT",
    "EVHOST_CATALOG",  "EVHOST_SYSTEMS",  "EVHOST_SEQUENCE",   "EVHOST_LINKS",    "EVHOST_GROUP",
    "EVHOST_OUTLET",   "EVHOST_REFUSALS", "EVHOST_NOT_OPEN",   "EVHOST_NOT_INPUT", "EVHOST_INVALID",
    "EVHOST_FULL",     "EVHOST_LOW_SPACE", "EVHOST_DAMAGED",   "EVHOST_UNSAVED"};

const char *root_host_rc_name(evhost_rc result) {
    size_t count = sizeof HOST_RC_NAMES / sizeof HOST_RC_NAMES[0];
    if ((size_t)result >= count) return "EVHOST_UNKNOWN";
    return HOST_RC_NAMES[result];
}

void root_line_open(root_job *job, core_buf_t *line) {
    if (!core_buf_init(line, job->memory->line, sizeof job->memory->line)) {
        *line = (core_buf_t){.data = NULL, .cap = 0, .len = 0, .overflow = true};
        return;
    }
    root_line_put(line, job->config->program);
    root_line_put(line, ": ");
}

void root_line_put(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

void root_line_say(root_job *job, core_buf_t *line, bool error) {
    job->world->say(job->world->context, error, core_buf_str(line));
}

int root_fail_on(root_job *job, const char *text, core_str_t detail) {
    core_buf_t line;
    root_line_open(job, &line);
    root_line_put(&line, text);
    core_buf_put_str(&line, detail);
    root_line_say(job, &line, true);
    return ROOT_EXIT_FAILED;
}

int root_fail(root_job *job, const char *text) {
    return root_fail_on(job, text, (core_str_t){NULL, 0});
}

void root_say_lines(root_job *job, core_str_t lines) {
    size_t start = 0;
    for (size_t index = 0; index <= lines.len; index++) {
        if (index < lines.len && lines.ptr[index] != '\n') continue;
        if (index > start) (void)root_fail_on(job, "", (core_str_t){lines.ptr + start, index - start});
        start = index + 1;
    }
}
