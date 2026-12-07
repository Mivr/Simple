#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/sim/hostsim/src/hostsim_internal.h"

static const char *const SERVE_WORDS[] = {"hostsim", "serve",         "--dir",
                                          "/srv/hostsim", "--port", "8080",
                                          "--credentials", "/etc/hostsim/credentials"};

static const char CREDENTIALS_NAME[] = "credentials";

static ports_lock_err_t lock_acquire(void *context, core_str_t key, uint64_t deadline) {
    hostsim *sim = context;
    (void)key;
    (void)deadline;
    if (sim->lock_busy || sim->lock_held) return PORTS_LOCK_E_BUSY;
    sim->lock_held = true;
    return PORTS_LOCK_OK;
}

static ports_lock_err_t lock_release(void *context) {
    hostsim *sim = context;
    if (!sim->lock_held) return PORTS_LOCK_E_NOT_HELD;
    sim->lock_held = false;
    return PORTS_LOCK_OK;
}

static bool lock_held(void *context) {
    const hostsim *sim = context;
    return sim->lock_held;
}

static const ports_lock_ops_t LOCK_OPS = {.acquire = lock_acquire, .release = lock_release, .held = lock_held};

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    hostsim *sim = context;
    (void)path;
    if (place < ROOT_PLACE_DATA || place > ROOT_PLACE_CREDENTIALS) return false;
    *files = hostsim_files(sim, place);
    return true;
}

static void say(void *context, const root_said *said) {
    hostsim *sim = context;
    hostsim_line *kept;
    core_str_t line = said->line;
    size_t len = line.len < HOSTSIM_LINE_BYTES - 1u ? line.len : HOSTSIM_LINE_BYTES - 1u;
    if (sim->line_count >= HOSTSIM_LINES) return;
    kept = &sim->lines[sim->line_count++];
    kept->error = said->error;
    kept->said_ms = hostsim_now_of(sim);
    memset(kept->text, 0, sizeof kept->text);
    if (len > 0) memcpy(kept->text, line.ptr, len);
}

static bool stopping(void *context) {
    hostsim *sim = context;
    sim->turns++;
    if (sim->stop_once || sim->stop_asked || sim->turns == sim->stop_after) {
        sim->stop_once = false;
        return true;
    }
    return false;
}

void hostsim_world_init(hostsim *sim) {
    root_world *world = &sim->world;
    memset(world, 0, sizeof *world);
    world->context = sim;
    world->open = open_place;
    world->say = say;
    world->stopping = stopping;
    world->mono = simclock_port(&sim->clock);
    world->wall = simclock_wall_port(&sim->clock);
    world->random = simrng_port(&sim->random);
    world->lock = (ports_lock_t){.ops = &LOCK_OPS, .ctx = sim};
    world->listener = &sim->listener;
    world->transport = hostsim_transport(sim);
}

static bool word_put(hostsim *sim, uint32_t index, const char *word) {
    size_t len = strlen(word);
    if (index >= HOSTSIM_WORDS || len >= HOSTSIM_WORD_BYTES) return false;
    memset(sim->word_bytes[index], 0, HOSTSIM_WORD_BYTES);
    memcpy(sim->word_bytes[index], word, len);
    sim->word_list[index] = sim->word_bytes[index];
    return true;
}

bool hostsim_words_init(hostsim *sim) {
    uint32_t count = (uint32_t)(sizeof SERVE_WORDS / sizeof SERVE_WORDS[0]);
    bool fine = true;
    for (uint32_t index = 0; index < count; index++) fine = fine && word_put(sim, index, SERVE_WORDS[index]);
    if (sim->config.origin != NULL) {
        fine = fine && word_put(sim, count, "--origin") && word_put(sim, count + 1u, sim->config.origin);
        count += 2u;
    }
    sim->words = (root_words){.count = (int)count, .words = sim->word_list};
    return fine;
}

static bool default_credentials(hostsim *sim) {
    core_buf_t text;
    if (!core_buf_init(&text, sim->credentials, sizeof sim->credentials)) return false;
    core_buf_put_str(&text, core_str_from_cstr("ACCESS_ISSUER="));
    core_buf_put_str(&text, hostsim_setting("issuer"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_AUDIENCE="));
    core_buf_put_str(&text, hostsim_setting("audience"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_READER_CLIENT_ID="));
    core_buf_put_str(&text, hostsim_setting("reader_client_id"));
    core_buf_put_str(&text, core_str_from_cstr("\nACCESS_MODE=enforce\n"));
    return !core_buf_overflow(&text);
}

bool hostsim_credentials_init(hostsim *sim) {
    ports_kfs_t files = simfs_port(&sim->secret_fs);
    core_str_t name = {CREDENTIALS_NAME, sizeof CREDENTIALS_NAME - 1u};
    const char *text = sim->config.credentials;
    if (text == NULL && !default_credentials(sim)) return false;
    if (text == NULL) text = sim->credentials;
    return files.ops->replace(files.ctx, name, text, strlen(text), 0600) == PORTS_KFS_OK;
}

uint32_t hostsim_said(const hostsim *sim, const char *text) {
    uint32_t found = 0;
    if (sim == NULL || text == NULL) return 0;
    for (uint32_t index = 0; index < sim->line_count; index++) {
        if (strstr(sim->lines[index].text, text) != NULL) found++;
    }
    return found;
}

const hostsim_line *hostsim_line_at(const hostsim *sim, uint32_t index) {
    return sim != NULL && index < sim->line_count ? &sim->lines[index] : NULL;
}

uint32_t hostsim_line_count(const hostsim *sim) {
    return sim == NULL ? 0 : sim->line_count;
}
