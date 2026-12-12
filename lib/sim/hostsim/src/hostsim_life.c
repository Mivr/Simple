#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/hostsim/src/hostsim_internal.h"

typedef struct hostsim_watch {
    uint64_t seen;
    uint32_t still;
} hostsim_watch;

static bool config_usable(const hostsim_config *config) {
    const root_config *root;
    if (config == NULL || config->root == NULL) return false;
    root = config->root;
    if (root->host == NULL || root->host->application == NULL || root->program == NULL) return false;
    if (root->front >= root->host->application->system_count) return false;
    return root->keys_selector != NULL && root->endpoints_selector != NULL;
}

static void files_init(hostsim *sim) {
    const hostsim_place *blobs = &sim->config.blobs;
    (void)simfs_init(&sim->data_fs, sim->data_storage, sizeof sim->data_storage, HOSTSIM_DATA_FILES, HOSTSIM_DATA_BYTES);
    if (blobs->storage == NULL ||
        !simfs_init(&sim->blob_fs, blobs->storage, blobs->storage_bytes, HOSTSIM_BLOB_FILES, blobs->data_bytes)) {
        (void)simfs_init(&sim->blob_fs, sim->blob_storage, sizeof sim->blob_storage, HOSTSIM_BLOB_FILES,
                         HOSTSIM_BLOB_BYTES);
    }
    (void)simfs_init(&sim->secret_fs, sim->secret_storage, sizeof sim->secret_storage, HOSTSIM_SECRET_FILES,
                     HOSTSIM_SECRET_BYTES);
    if (sim->config.data.ops == NULL) sim->config.data = simfs_port(&sim->data_fs);
}

bool hostsim_init(hostsim *sim, const hostsim_config *config) {
    if (sim == NULL || !config_usable(config)) return false;
    memset(sim, 0, offsetof(hostsim, clients));
    sim->config = *config;
    simclock_init(&sim->clock, HOSTSIM_CLOCK_START_MS);
    simclock_wall_set(&sim->clock, config->wall_start != 0 ? config->wall_start : HOSTSIM_WALL_START, 0);
    simrng_seed(&sim->random, HOSTSIM_RANDOM_SEED);
    files_init(sim);
    (void)plis_init(&sim->listener, hostsim_listener_table(), sim);
    hostsim_world_init(sim);
    sim->job = (root_job){.world = &sim->world, .memory = &sim->memory, .config = config->root};
    sim->code = ROOT_EXIT_OK;
    return hostsim_words_init(sim) && hostsim_credentials_init(sim);
}

static bool any_dead(hostsim *sim) {
    return hostsim_place_dead(sim, HOSTSIM_PLACE_DATA) || hostsim_place_dead(sim, HOSTSIM_PLACE_BLOBS);
}

static void wipe(void *bytes, size_t len) {
    volatile unsigned char *cursor = bytes;
    for (size_t index = 0; index < len; index++) cursor[index] = 0;
}

static int32_t finish(hostsim *sim, int32_t code) {
    root_memory *memory = &sim->memory;
    secrets_forget(&memory->store);
    wipe(&memory->access, sizeof memory->access);
    wipe(memory->why, sizeof memory->why);
    evhost_close(&memory->host);
    if (memory->listening) (void)plis_close(sim->world.listener);
    if (memory->locked) (void)sim->world.lock.ops->release(sim->world.lock.ctx);
    memory->listening = false;
    memory->locked = false;
    sim->running = false;
    sim->code = code;
    return code;
}

static int32_t ended(hostsim *sim, int32_t code) {
    if (!any_dead(sim)) return finish(sim, code);
    hostsim_crash(sim);
    return HOSTSIM_CRASHED;
}

static int32_t begin(hostsim *sim) {
    root_job *job = &sim->job;
    int32_t code;
    memset(&sim->memory, 0, sizeof sim->memory);
    if (!root_args_parse(&sim->words, &sim->memory.args)) return ROOT_EXIT_USAGE;
    code = root_load(job);
    if (code == ROOT_GOING) code = root_access_check(job);
    if (code == ROOT_GOING) code = root_start_check(job);
    if (code == ROOT_GOING) code = root_start(job);
    return code;
}

static int32_t serve(hostsim *sim) {
    int32_t code;
    sim->stop_once = true;
    code = root_serve(&sim->job);
    sim->stop_once = false;
    return code == ROOT_EXIT_OK && sim->memory.listening ? ROOT_GOING : code;
}

int32_t hostsim_start(hostsim *sim) {
    int32_t code;
    if (sim == NULL || sim->config.root == NULL) return ROOT_EXIT_FAILED;
    if (sim->running) return HOSTSIM_RUNNING;
    hostsim_revive(sim);
    (void)plis_init(&sim->listener, hostsim_listener_table(), sim);
    sim->stop_asked = false;
    sim->starts++;
    code = begin(sim);
    if (code == ROOT_GOING) code = serve(sim);
    if (code != ROOT_GOING) return ended(sim, code);
    sim->running = true;
    sim->code = HOSTSIM_RUNNING;
    return HOSTSIM_RUNNING;
}

int32_t hostsim_turn(hostsim *sim) {
    int32_t code;
    if (sim == NULL) return ROOT_EXIT_FAILED;
    if (!sim->running) return sim->code;
    code = root_turn(&sim->job);
    if (code == ROOT_GOING && !any_dead(sim)) return HOSTSIM_RUNNING;
    return ended(sim, code);
}

int32_t hostsim_stop(hostsim *sim) {
    int32_t code;
    if (sim == NULL) return ROOT_EXIT_FAILED;
    if (!sim->running) return sim->code;
    sim->stop_asked = true;
    code = hostsim_turn(sim);
    sim->stop_asked = false;
    return code;
}

void hostsim_crash(hostsim *sim) {
    if (sim == NULL) return;
    hostsim_net_died(sim);
    sim->lock_held = false;
    sim->running = false;
    sim->code = HOSTSIM_CRASHED;
    (void)plis_init(&sim->listener, hostsim_listener_table(), sim);
}

bool hostsim_running(const hostsim *sim) {
    return sim != NULL && sim->running;
}

static bool stuck(const hostsim *sim, hostsim_watch *watch) {
    uint64_t now = hostsim_now_of(sim);
    watch->still = now == watch->seen ? watch->still + 1u : 0;
    watch->seen = now;
    return watch->still >= HOSTSIM_STUCK_TURNS;
}

static uint64_t later(uint64_t moment, uint64_t millis) {
    return moment > UINT64_MAX - millis ? UINT64_MAX : moment + millis;
}

int32_t hostsim_run_for(hostsim *sim, uint64_t millis) {
    hostsim_watch watch = {0, 0};
    uint64_t until;
    int32_t code;
    if (sim == NULL) return ROOT_EXIT_FAILED;
    until = later(hostsim_now_of(sim), millis);
    code = sim->running ? HOSTSIM_RUNNING : sim->code;
    while (code == HOSTSIM_RUNNING && hostsim_now_of(sim) < until) {
        code = hostsim_turn(sim);
        if (code == HOSTSIM_RUNNING && stuck(sim, &watch)) return HOSTSIM_STUCK;
    }
    return code;
}

static uint32_t clock_second(const drvclock *clock_driver, uint64_t now) {
    uint64_t seconds;
    if (!clock_driver->started || now <= clock_driver->origin_ms) return 0;
    seconds = (now - clock_driver->origin_ms) / DRVCLOCK_SECOND_MS;
    return seconds >= UINT32_MAX ? UINT32_MAX - 1u : seconds & UINT32_MAX;
}

static bool clock_asked(const drvclock *clock_driver, uint64_t now) {
    uint32_t next = clock_second(clock_driver, now) + 1u;
    for (uint16_t index = 0; index < clock_driver->config.binding_count; index++) {
        uint32_t due = drvclock_due(clock_driver, index);
        if (due != 0 && due <= next) return true;
    }
    return false;
}

static bool driver_idle(const hostsim *sim, uint8_t index) {
    const root_memory *memory = &sim->memory;
    const drv *driver = &memory->loop.drivers[index];
    if (index == ROOT_SLOT_CLOCK && memory->clock.config.mode == DRVCLOCK_DENSE) return !memory->clock.inlet.holding;
    return driver->idle_ms(driver->self) != 0 && !driver->busy(driver->self);
}

static bool drivers_idle(const hostsim *sim) {
    const drvloop *loop = &sim->memory.loop;
    if (loop->stopped || loop->work_left) return false;
    for (uint8_t index = 0; index < loop->config.driver_count; index++) {
        if (!driver_idle(sim, index)) return false;
    }
    return true;
}

bool hostsim_calm(const hostsim *sim) {
    const root_memory *memory = &sim->memory;
    if (!drivers_idle(sim) || drv_inlet_holding(&memory->issuer_inlet)) return false;
    for (uint32_t index = 0; index < sim->client_count; index++) {
        if (hostsim_client_due(sim, index)) return false;
    }
    return true;
}

static bool quiet_for(const hostsim *sim, uint64_t *calm_from) {
    uint64_t now = hostsim_now_of(sim);
    if (!hostsim_calm(sim)) {
        *calm_from = UINT64_MAX;
        return false;
    }
    if (*calm_from == UINT64_MAX) *calm_from = now;
    return now - *calm_from >= HOSTSIM_QUIET_MS;
}

int32_t hostsim_quiesce(hostsim *sim) {
    hostsim_watch watch = {0, 0};
    uint64_t calm_from = UINT64_MAX;
    uint64_t began;
    int32_t code;
    if (sim == NULL) return ROOT_EXIT_FAILED;
    began = hostsim_now_of(sim);
    code = sim->running ? HOSTSIM_RUNNING : sim->code;
    while (code == HOSTSIM_RUNNING && !quiet_for(sim, &calm_from)) {
        if (hostsim_now_of(sim) - began >= HOSTSIM_QUIESCE_MOST_MS) return HOSTSIM_NOT_QUIET;
        code = hostsim_turn(sim);
        if (code == HOSTSIM_RUNNING && stuck(sim, &watch)) return HOSTSIM_STUCK;
    }
    return code;
}

void hostsim_advance(hostsim *sim, uint64_t millis) {
    if (sim != NULL) simclock_advance(&sim->clock, millis);
}

uint64_t hostsim_now_of(const hostsim *sim) {
    return sim->world.mono.ops->now_ms(sim->world.mono.ctx);
}

uint64_t hostsim_now(const hostsim *sim) {
    return sim == NULL ? 0 : hostsim_now_of(sim);
}

void hostsim_wall_set(hostsim *sim, int64_t utc_seconds) {
    if (sim != NULL) simclock_wall_set(&sim->clock, utc_seconds, 0);
}

int64_t hostsim_wall_ms(const hostsim *sim) {
    if (sim == NULL) return 0;
    return sim->clock.wall_sec * DRVCLOCK_SECOND_MS + (int64_t)sim->clock.wall_ms;
}

bool hostsim_asked(const hostsim *sim) {
    return sim != NULL && sim->config.root != NULL && sim->config.root->clock_mode == DRVCLOCK_ASKED;
}

static bool asked_next(hostsim *sim) {
    const drvclock *clock_driver = &sim->memory.clock;
    uint64_t now = hostsim_now_of(sim);
    uint64_t at;
    if (clock_driver->config.mode != DRVCLOCK_ASKED || !clock_asked(clock_driver, now)) return false;
    at = clock_driver->origin_ms + ((uint64_t)clock_second(clock_driver, now) + 1u) * DRVCLOCK_SECOND_MS;
    if (at > now) simclock_advance(&sim->clock, at - now);
    return true;
}

static int32_t settle_turns(hostsim *sim, bool chase) {
    hostsim_watch watch = {0, 0};
    uint64_t began;
    int32_t code;
    began = hostsim_now_of(sim);
    code = sim->running ? HOSTSIM_RUNNING : sim->code;
    while (code == HOSTSIM_RUNNING && (!hostsim_calm(sim) || (chase && asked_next(sim)))) {
        if (hostsim_now_of(sim) - began >= HOSTSIM_QUIESCE_MOST_MS) return HOSTSIM_NOT_QUIET;
        code = hostsim_turn(sim);
        if (code == HOSTSIM_RUNNING && stuck(sim, &watch)) return HOSTSIM_STUCK;
    }
    return code;
}

static int32_t settle_with(hostsim *sim, bool chase) {
    int32_t code;
    if (sim == NULL) return ROOT_EXIT_FAILED;
    if (sim->memory.clock.config.mode != DRVCLOCK_ASKED) return hostsim_quiesce(sim);
    sim->settling = true;
    code = settle_turns(sim, chase);
    sim->settling = false;
    return code;
}

int32_t hostsim_settle(hostsim *sim) {
    return settle_with(sim, true);
}

int32_t hostsim_settle_calm(hostsim *sim) {
    return settle_with(sim, false);
}
