#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"

static bool application_sound(const ev_application *application, uint16_t front) {
    return application != NULL && application->systems != NULL && front < application->system_count &&
           application->systems[front] != NULL;
}

static bool settings_sound(const root_config *config) {
    if (config->setting_count == 0) return true;
    if (config->settings == NULL || config->setting_count > ROOT_SETTINGS) return false;
    for (uint16_t index = 0; index < config->setting_count; index++) {
        if (config->settings[index].make == NULL || config->settings[index].selector == NULL) return false;
    }
    return true;
}

static bool config_sound(const root_config *config) {
    if (config == NULL || config->program == NULL || config->program[0] == '\0' || config->host == NULL) return false;
    if (!application_sound(config->host->application, config->front)) return false;
    if (config->binding_count > 0 && config->bindings == NULL) return false;
    if (!settings_sound(config)) return false;
    return config->keys_selector != NULL && config->endpoints_selector != NULL;
}

static bool world_sound(const root_world *world) {
    if (world == NULL || world->open == NULL || world->say == NULL || world->stopping == NULL) return false;
    if (world->lock.ops == NULL || world->mono.ops == NULL || world->listener == NULL) return false;
    return world->transport.exchange != NULL;
}

root_crew root_crew_of(const root_job *job) {
    return (root_crew){.world = job->world, .memory = job->memory, .program = job->config->program};
}

static int32_t usage(root_job *job) {
    root_crew crew = root_crew_of(job);
    core_buf_t line;
    if (!core_buf_init(&line, job->memory->line, sizeof job->memory->line)) return ROOT_EXIT_USAGE;
    root_line_put(&line, "usage: ");
    root_line_put(&line, job->config->program);
    root_line_put(&line, " serve --dir D --port P [--origin O]... [--credentials PATH]");
    root_line_say(&crew, &line, true);
    return ROOT_EXIT_USAGE;
}

int32_t root_load(root_job *job) {
    root_crew crew = root_crew_of(job);
    return root_credentials_load(&crew);
}

int32_t root_access_check(root_job *job) {
    root_crew crew = root_crew_of(job);
    return root_access_take(&crew);
}

static int32_t settings_check(root_job *job) {
    root_crew crew = root_crew_of(job);
    job->memory->settings = job->config->settings;
    job->memory->setting_count = job->config->setting_count;
    return root_settings_check(&crew);
}

int32_t root_start_check(root_job *job) {
    root_crew crew = root_crew_of(job);
    char *problem = job->memory->problem;
    if (job->config->check == NULL) return settings_check(job);
    memset(problem, 0, ROOT_PROBLEM_BYTES);
    if (job->config->check(job->config->check_context, problem, ROOT_PROBLEM_BYTES)) return settings_check(job);
    problem[ROOT_PROBLEM_BYTES - 1u] = '\0';
    return root_fail_on(&crew, "the tool table is invalid: ", core_str_from_cstr(problem));
}

int32_t root_serve(root_job *job) {
    root_crew crew = root_crew_of(job);
    return root_serve_all(&crew);
}

int32_t root_turn(root_job *job) {
    root_crew crew = root_crew_of(job);
    return root_turn_one(&crew);
}

static int32_t begin(root_job *job, const root_words *words) {
    int32_t code;
    if (!root_args_parse(words, &job->memory->args)) return usage(job);
    code = root_load(job);
    if (code == ROOT_GOING) code = root_access_check(job);
    if (code == ROOT_GOING) code = root_start_check(job);
    return code;
}

int32_t root_run(const root_world *world, root_memory *memory, const root_config *config, const root_words *words) {
    root_job job = {.world = world, .memory = memory, .config = config};
    root_crew crew;
    int32_t code;
    if (memory == NULL || !world_sound(world)) return ROOT_EXIT_FAILED;
    memset(memory, 0, sizeof *memory);
    if (!config_sound(config)) {
        root_said said = {.line = core_str_from_cstr("root: the root configuration is invalid"), .error = true};
        world->say(world->context, &said);
        return ROOT_EXIT_FAILED;
    }
    crew = root_crew_of(&job);
    code = begin(&job, words);
    if (code == ROOT_GOING) code = root_start(&job);
    if (code == ROOT_GOING) code = root_serve(&job);
    return root_exit(&crew, code);
}
