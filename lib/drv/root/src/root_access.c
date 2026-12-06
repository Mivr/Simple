#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/fmt/keyset/keyset.h"

enum { READER_FIRST_BYTE = 0x21, READER_LAST_BYTE = 0x7E };

typedef struct root_access_values {
    core_str_t issuer;
    core_str_t audience;
    core_str_t mode;
    core_str_t reader;
} root_access_values;

static const char NO_ISSUER[] = "the credentials file lacks ACCESS_ISSUER";
static const char NO_AUDIENCE[] = "the credentials file lacks ACCESS_AUDIENCE";
static const char BAD_MODE[] = "ACCESS_MODE must be log or enforce";
static const char BAD_ISSUER[] = "ACCESS_ISSUER must be https:// followed by a host name";
static const char BAD_AUDIENCE[] = "ACCESS_AUDIENCE must be 1 to 128 printable ASCII characters";
static const char BAD_READER[] = "ACCESS_READER_CLIENT_ID must be 1 to 128 printable ASCII characters";

static bool split_path(char *dir, core_str_t path, core_str_t *name) {
    size_t cut = path.len;
    while (cut > 0 && path.ptr[cut - 1u] != '/') cut--;
    *name = (core_str_t){path.ptr + cut, path.len - cut};
    if (cut == 0) {
        memcpy(dir, ".", 2);
    } else {
        size_t dir_len = cut == 1 ? 1u : cut - 1u;
        memcpy(dir, path.ptr, dir_len);
        dir[dir_len] = '\0';
    }
    return name->len > 0;
}

int root_load(root_job *job) {
    root_memory *memory = job->memory;
    const root_world *world = job->world;
    core_str_t name = {NULL, 0};
    ports_kfs_t files = {NULL, NULL};
    core_buf_t why;
    if (memory->args.credentials.ptr == NULL) return ROOT_GOING;
    if (!split_path(memory->path, memory->args.credentials, &name) ||
        !world->open(world->context, ROOT_PLACE_CREDENTIALS, memory->path, &files)) {
        return root_fail(job, "cannot read the credentials file");
    }
    if (!core_buf_init(&why, memory->why, sizeof memory->why)) return root_fail(job, "cannot read the credentials file");
    if (secrets_load(&memory->store, files, name, &why) != SECRETS_OK) {
        if (core_buf_len(&why) == 0) return root_fail(job, "cannot read the credentials file");
        root_say_lines(job, core_buf_str(&why));
        return ROOT_EXIT_FAILED;
    }
    root_say_lines(job, core_buf_str(&why));
    return ROOT_GOING;
}

static bool mode_of(core_str_t mode, uint8_t *chosen) {
    *chosen = ROOT_MODE_ENFORCE;
    if (mode.ptr == NULL || core_str_eq(mode, core_str_from_cstr("enforce"))) return true;
    *chosen = ROOT_MODE_LOG;
    return core_str_eq(mode, core_str_from_cstr("log"));
}

static bool reader_ok(core_str_t reader) {
    if (reader.ptr == NULL) return true;
    if (reader.len == 0 || reader.len > EDGETOKEN_AUDIENCE_MAX) return false;
    for (size_t index = 0; index < reader.len; index++) {
        unsigned char byte = (unsigned char)reader.ptr[index];
        if (byte < READER_FIRST_BYTE || byte > READER_LAST_BYTE) return false;
    }
    return true;
}

static const char *problem_of(const root_access_values *values, uint8_t *mode) {
    core_str_t host = {NULL, 0};
    edgetoken_config_t settings = {values->issuer, values->audience};
    if (values->issuer.ptr == NULL) return NO_ISSUER;
    if (values->audience.ptr == NULL) return NO_AUDIENCE;
    if (!mode_of(values->mode, mode)) return BAD_MODE;
    if (values->issuer.len > EDGETOKEN_ISSUER_MAX || !keyset_issuer_host(values->issuer, &host)) return BAD_ISSUER;
    if (values->audience.len > EDGETOKEN_AUDIENCE_MAX || !edgetoken_config_ok(&settings)) return BAD_AUDIENCE;
    return reader_ok(values->reader) ? NULL : BAD_READER;
}

static core_str_t keep(char *into, size_t capacity, core_str_t value) {
    memset(into, 0, capacity);
    if (value.len > 0 && value.len <= capacity) memcpy(into, value.ptr, value.len);
    return (core_str_t){into, value.len <= capacity ? value.len : 0};
}

static core_str_t local(const root_memory *memory, const char *name) {
    return secrets_local(&memory->store, core_str_from_cstr(name));
}

static void fill_edge(root_memory *memory, const root_access_values *values) {
    root_access *access = &memory->access;
    edge_access_config *edge = &access->edge;
    edge->issuer = keep(access->issuer, sizeof access->issuer, values->issuer);
    edge->audience = keep(access->audience, sizeof access->audience, values->audience);
    edge->reader_client_id = keep(access->reader, sizeof access->reader, values->reader);
    edge->origin_count = memory->args.origin_count;
    for (uint8_t index = 0; index < memory->args.origin_count && index < EDGE_ORIGINS; index++) {
        edge->origins[index] = memory->args.origins[index];
    }
    edge->mode = access->mode;
    if (!keyset_issuer_host(edge->issuer, &access->host)) access->host = (core_str_t){NULL, 0};
}

int root_access_check(root_job *job) {
    root_memory *memory = job->memory;
    root_access_values values = {local(memory, "ACCESS_ISSUER"), local(memory, "ACCESS_AUDIENCE"),
                                 local(memory, "ACCESS_MODE"), local(memory, "ACCESS_READER_CLIENT_ID")};
    const char *problem = problem_of(&values, &memory->access.mode);
    if (problem != NULL) return root_fail(job, problem);
    fill_edge(memory, &values);
    return ROOT_GOING;
}

int root_start_check(root_job *job) {
    char *problem = job->memory->problem;
    if (job->config->check == NULL) return ROOT_GOING;
    memset(problem, 0, ROOT_PROBLEM_BYTES);
    if (job->config->check(job->config->check_context, problem, ROOT_PROBLEM_BYTES)) return ROOT_GOING;
    problem[ROOT_PROBLEM_BYTES - 1u] = '\0';
    return root_fail_on(job, "the tool table is invalid: ", core_str_from_cstr(problem));
}
