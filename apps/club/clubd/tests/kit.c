#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/tests/kit.h"
#include "apps/club/app/club_app.h"
#include "lib/base/core/buf.h"
#include "lib/mod/endpoints/catalog/endpoints_complete.h"

enum { BODY_BYTES = 1024, DECLARING_TICKS = 30, TICK_MS = 1000 };

hostsim clubd_kit_sim;

const char kit_usage[] = "usage: clubd serve --dir D --port P [--origin O]... [--credentials PATH]";

static char tool_body[BODY_BYTES];

bool kit_ready(const char *credentials) {
    hostsim_config given = {.root = &clubd_root_config, .credentials = credentials};
    return club_disk_ready(&given) && hostsim_init(&clubd_kit_sim, &given);
}

bool clubd_kit_quiet(void) {
    return hostsim_quiesce(&clubd_kit_sim) == HOSTSIM_RUNNING;
}

bool clubd_kit_serving(void) {
    return kit_ready(NULL) && hostsim_serve_keys(&clubd_kit_sim) == 1 && hostsim_start(&clubd_kit_sim) == HOSTSIM_RUNNING && clubd_kit_quiet();
}

static bool declared(void) {
    uint32_t table_bytes = 0;
    uint32_t front_bytes = 0;
    const endpoints_state *table = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "endpoints.table", &table_bytes);
    const declare_table *front = hostsim_state(&clubd_kit_sim, CLUB_FRONT, "declare.table", &front_bytes);
    if (table_bytes != sizeof(endpoints_state) || front_bytes != sizeof(declare_table)) return false;
    return endpoints_complete(table, front);
}

bool kit_declared(void) {
    for (uint32_t tick = 0; tick < DECLARING_TICKS && !declared(); tick++) {
        if (hostsim_run_for(&clubd_kit_sim, TICK_MS) != HOSTSIM_RUNNING || !clubd_kit_quiet()) return false;
    }
    return declared();
}

bool clubd_kit_stopped(void) {
    return hostsim_stop(&clubd_kit_sim) == ROOT_EXIT_OK;
}

static bool after_listening(void *context) {
    const hostsim *sim = context;
    return sim->memory.listening;
}

int32_t clubd_kit_run(char *const *words, uint32_t count) {
    static char *given[KIT_WORDS_MAX];
    root_words list = {.count = (int)count, .words = given};
    if (count > KIT_WORDS_MAX) return -1;
    memcpy(given, words, count * sizeof given[0]);
    memset(&clubd_kit_sim.memory, 0, sizeof clubd_kit_sim.memory);
    clubd_kit_sim.world.stopping = after_listening;
    return root_run(&clubd_kit_sim.world, &clubd_kit_sim.memory, &clubd_root_config, &list);
}

int kit_run_serve(char *const *options, uint32_t count) {
    static char *given[KIT_WORDS_MAX];
    static char program[] = "clubd";
    static char serve[] = "serve";
    if (count + 2u > KIT_WORDS_MAX) return -1;
    given[0] = program;
    given[1] = serve;
    memcpy(given + 2, options, count * sizeof given[0]);
    return clubd_kit_run(given, count + 2u);
}

uint32_t kit_said(const char *text) {
    return hostsim_said(&clubd_kit_sim, text);
}

bool kit_said_error(const char *text) {
    for (uint32_t index = 0; index < hostsim_line_count(&clubd_kit_sim); index++) {
        const hostsim_line *line = hostsim_line_at(&clubd_kit_sim, index);
        if (line->error && strstr(line->text, text) != NULL) return true;
    }
    return false;
}

bool kit_data_put(const char *name, const char *text) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    core_str_t file = core_str_from_cstr(name);
    return files.ops->replace(files.ctx, file, text, strlen(text), 0600) == PORTS_KFS_OK;
}

bool kit_data_has(const char *name) {
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    size_t size = 0;
    char byte[1];
    ports_kfs_err_t result = files.ops->read_all(files.ctx, core_str_from_cstr(name), byte, sizeof byte, &size);
    return result == PORTS_KFS_OK || result == PORTS_KFS_E_TOO_BIG;
}

uint32_t clubd_kit_tool(uint64_t at_ms, const char *tool, const char *arguments) {
    hostsim_request request = {.token = hostsim_token("caller01")};
    core_buf_t text;
    memset(tool_body, 0, sizeof tool_body);
    if (!core_buf_init(&text, tool_body, sizeof tool_body - 1u)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("{\"jsonrpc\":\"2.0\",\"id\":7,\"method\":\"tools/call\",\"params\":"));
    core_buf_put_str(&text, core_str_from_cstr("{\"name\":\""));
    core_buf_put_str(&text, core_str_from_cstr(tool));
    core_buf_put_str(&text, core_str_from_cstr("\",\"arguments\":{"));
    core_buf_put_str(&text, core_str_from_cstr(arguments));
    core_buf_put_str(&text, core_str_from_cstr("}}}"));
    if (core_buf_overflow(&text)) return 0;
    request.body = core_buf_str(&text);
    return hostsim_post(&clubd_kit_sim, at_ms, &request);
}

bool clubd_kit_answer_has(uint32_t client, const char *text) {
    core_str_t answer = hostsim_body_of(&clubd_kit_sim, client);
    return answer.len > 0 && core_str_find(answer, core_str_from_cstr(text)) != CORE_NPOS;
}

uint16_t clubd_kit_status_of(uint32_t client) {
    core_str_t answer = hostsim_answer_of(&clubd_kit_sim, client);
    uint16_t status = 0;
    if (answer.len < 12 || !core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 "))) return 0;
    for (size_t index = 9; index < 12; index++) {
        if (answer.ptr[index] < '0' || answer.ptr[index] > '9') return 0;
        status = (uint16_t)(status * 10u + (uint16_t)(answer.ptr[index] - '0'));
    }
    return status;
}
