#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/tests/fixture.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/sim/simrng/simrng.h"

enum {
    DATA_FILES = 8,
    DATA_BYTES = 24 * 1024 * 1024,
    DATA_STORAGE_BYTES = DATA_BYTES + 64 * 1024,
    BLOB_FILES = 16,
    BLOB_BYTES = 4 * 1024 * 1024,
    BLOB_STORAGE_BYTES = BLOB_BYTES + 64 * 1024,
    SECRET_FILES = 2,
    SECRET_BYTES = 2 * CREDFILE_BYTES,
    SECRET_STORAGE_BYTES = SECRET_BYTES + 8 * 1024,
    MEMORY_BYTES = 4 * 1024 * 1024,
    SCRATCH_BYTES = 64 * 1024,
    TABLE_KINDS = 64,
    TABLE_REFS = 64,
    TABLE_INSTANCES = 4,
    BLOCK_BYTES = 512,
    GROUP_STEPS = 8,
    RANDOM_SEED = 29,
    WORDS_MOST = 16,
    WORD_BYTES = 256,
    DEFAULT_BINDINGS = 6
};

typedef struct host_room {
    evplan_kind kinds[TABLE_KINDS];
    evplan_ref refs[TABLE_REFS];
    evplan_instance instances[TABLE_INSTANCES];
    _Alignas(8) unsigned char memory[MEMORY_BYTES];
    _Alignas(8) unsigned char scratch[SCRATCH_BYTES];
} host_room;

root_memory fx_memory;
root_world fx_world;
root_config fx_config;
root_binding fx_bindings[FX_BINDINGS];
simclock_t fx_clock;
simfs_t fx_data_fs;
simfs_t drv_root_fx_blob_fs;
simfs_t fx_secret_fs;
uint8_t fx_refused_place;
char fx_credentials_dir[FX_LINE_BYTES];

static _Alignas(16) unsigned char data_storage[DATA_STORAGE_BYTES];
static _Alignas(16) unsigned char blob_storage[BLOB_STORAGE_BYTES];
static _Alignas(16) unsigned char secret_storage[SECRET_STORAGE_BYTES];
static host_room room;
static evhost_config hosting;
static simrng_t rng;
static plis_t listener;
static char word_bytes[WORDS_MOST][WORD_BYTES];
static char *word_list[WORDS_MOST];

static const char CREDENTIALS[] = "ACCESS_ISSUER=https://issuer.example\n"
                                  "ACCESS_AUDIENCE=demo-audience\n"
                                  "ACCESS_READER_CLIENT_ID=demo-reader\n"
                                  "ACCESS_MODE=enforce\n";

static const char *const SERVE_WORDS[] = {"demo", "serve", "--dir", "/srv/demo", "--port", "8080",
                                          "--credentials", "/etc/demo/credentials"};

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    (void)context;
    fx_opens++;
    if (place == ROOT_PLACE_CREDENTIALS) {
        memset(fx_credentials_dir, 0, sizeof fx_credentials_dir);
        for (size_t index = 0; index + 1u < sizeof fx_credentials_dir && path[index] != '\0'; index++) {
            fx_credentials_dir[index] = path[index];
        }
    }
    if (place == fx_refused_place) return false;
    if (place == ROOT_PLACE_DATA) *files = simfs_port(&fx_data_fs);
    if (place == ROOT_PLACE_BLOBS) *files = simfs_port(&drv_root_fx_blob_fs);
    if (place == ROOT_PLACE_CREDENTIALS) *files = simfs_port(&fx_secret_fs);
    return place >= ROOT_PLACE_DATA && place <= ROOT_PLACE_CREDENTIALS;
}

evhost_config fx_template(void) {
    evhost_config config;
    memset(&config, 0, sizeof config);
    config.application = &fx_application;
    config.tables = (evplan_tables){room.kinds, TABLE_KINDS, room.refs, TABLE_REFS, room.instances, TABLE_INSTANCES};
    config.memory = (evhost_memory){.bytes = room.memory, .size = sizeof room.memory};
    config.group_bytes = FX_STEP_BYTES;
    config.window_bytes = RAWFILE_MIN_WINDOW_BYTES;
    config.scratch = room.scratch;
    config.scratch_bytes = sizeof room.scratch;
    config.block_bytes = BLOCK_BYTES;
    config.group_steps = GROUP_STEPS;
    config.check_states = true;
    return config;
}

static void default_bindings(void) {
    memset(fx_bindings, 0, sizeof fx_bindings);
    fx_bindings[0] = (root_binding){.system = FX_FRONT, .kind = FX_SEND, .driver = ROOT_DRIVER_SOCKET};
    fx_bindings[1] = (root_binding){.system = FX_FRONT, .kind = FX_RECEIVED, .driver = ROOT_DRIVER_SOCKET};
    fx_bindings[2] = (root_binding){.system = FX_FRONT, .kind = FX_REQUEST, .reply = FX_ANSWERED,
                                    .driver = ROOT_DRIVER_HTTPS};
    fx_bindings[3] = (root_binding){.system = FX_FRONT, .kind = FX_LINE, .driver = ROOT_DRIVER_CONSOLE};
    fx_bindings[4] = (root_binding){.system = FX_FRONT, .kind = FX_TICK, .driver = ROOT_DRIVER_CLOCK};
    fx_bindings[5] = (root_binding){.system = FX_FRONT, .kind = FX_REFUSED, .driver = ROOT_DRIVER_SOCKET};
}

static void default_config(void) {
    hosting = fx_template();
    default_bindings();
    memset(&fx_config, 0, sizeof fx_config);
    fx_config.host = &hosting;
    fx_config.program = "demo";
    fx_config.bindings = fx_bindings;
    fx_config.binding_count = DEFAULT_BINDINGS;
    fx_config.front = FX_FRONT;
    fx_config.issuer_kind = FX_ISSUER;
    fx_config.keys_selector = "desk.keys";
    fx_config.endpoints_selector = "desk.table";
}

static void default_world(void) {
    memset(&fx_world, 0, sizeof fx_world);
    fx_world.open = open_place;
    fx_world.say = fx_say;
    fx_world.stopping = fx_stopping;
    fx_world.mono = simclock_port(&fx_clock);
    fx_world.wall = simclock_wall_port(&fx_clock);
    fx_world.random = simrng_port(&rng);
    fx_world.lock = fx_lock_port();
    fx_world.listener = &listener;
    fx_world.transport = fx_transport();
}

static void reset_counters(void) {
    fx_requests = 0;
    fx_exchanges = 0;
    fx_exchanges_at_listen = 0;
    fx_lock_acquires = 0;
    fx_lock_releases = 0;
    fx_lock_busy = false;
    fx_lock_held = false;
    fx_port_in_use = false;
    fx_opens = 0;
    fx_refused_place = 0;
    fx_turns = 0;
    fx_turns_left = 0;
    fx_on_turn = NULL;
    fx_store_loaded_while_running = false;
}

static void reset_files(void) {
    (void)simfs_init(&fx_data_fs, data_storage, sizeof data_storage, DATA_FILES, DATA_BYTES);
    (void)simfs_init(&drv_root_fx_blob_fs, blob_storage, sizeof blob_storage, BLOB_FILES, BLOB_BYTES);
    (void)simfs_init(&fx_secret_fs, secret_storage, sizeof secret_storage, SECRET_FILES, SECRET_BYTES);
}

void root_fx_reset(void) {
    memset(&room, 0, sizeof room);
    memset(&fx_memory, 0, sizeof fx_memory);
    reset_files();
    simclock_init(&fx_clock, FX_CLOCK_START_MS);
    simclock_wall_set(&fx_clock, FX_WALL_SECONDS, 0);
    simrng_seed(&rng, RANDOM_SEED);
    (void)fx_listener_init(&listener);
    memset(&fx_front, 0, sizeof fx_front);
    memset(&fx_initial, 0, sizeof fx_initial);
    fx_set_endpoint("/mcp", true);
    fx_note_outlet(false);
    fx_use_rows(false);
    reset_counters();
    fx_lines_reset();
    default_config();
    default_world();
    (void)fx_write_credentials(CREDENTIALS);
}

bool fx_write_credentials(const char *text) {
    ports_kfs_t files = simfs_port(&fx_secret_fs);
    core_str_t name = core_str_from_cstr("credentials");
    return files.ops->replace(files.ctx, name, text, strlen(text), 0600) == PORTS_KFS_OK;
}

int32_t fx_run_words(const char *const *words, int32_t count) {
    int kept = count < WORDS_MOST ? count : WORDS_MOST;
    root_words given = {.count = kept, .words = word_list};
    for (int index = 0; index < kept; index++) {
        word_list[index] = NULL;
        if (words[index] == NULL) continue;
        memset(word_bytes[index], 0, WORD_BYTES);
        for (size_t at_byte = 0; at_byte + 1u < WORD_BYTES && words[index][at_byte] != '\0'; at_byte++) {
            word_bytes[index][at_byte] = words[index][at_byte];
        }
        word_list[index] = word_bytes[index];
    }
    return root_run(&fx_world, &fx_memory, &fx_config, &given);
}

int32_t fx_serve(uint32_t turns) {
    fx_turns_left = turns;
    return fx_run_words(SERVE_WORDS, (int)(sizeof SERVE_WORDS / sizeof SERVE_WORDS[0]));
}

bool fx_data_has(const char *name) {
    ports_kfs_t files = simfs_port(&fx_data_fs);
    unsigned char byte = 0;
    size_t got = 0;
    return files.ops->read_at(files.ctx, core_str_from_cstr(name), 0, &byte, 1, &got) == PORTS_KFS_OK;
}

uint64_t fx_data_size(const char *name) {
    static ports_kfs_dirent_t entries[DATA_FILES];
    ports_kfs_t files = simfs_port(&fx_data_fs);
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){NULL, 0}, entries, DATA_FILES, &count, &more) != PORTS_KFS_OK) return 0;
    for (uint32_t index = 0; index < count; index++) {
        if (strcmp(entries[index].name, name) == 0) return entries[index].size;
    }
    return 0;
}

bool fx_data_append(const char *name, const void *bytes, size_t len) {
    ports_kfs_t files = simfs_port(&fx_data_fs);
    return files.ops->append_sync(files.ctx, core_str_from_cstr(name), bytes, len) == PORTS_KFS_OK;
}

bool fx_data_put(const char *name, const char *text) {
    ports_kfs_t files = simfs_port(&fx_data_fs);
    return files.ops->replace(files.ctx, core_str_from_cstr(name), text, strlen(text), 0600) == PORTS_KFS_OK;
}

void fx_data_fault(uint32_t kind, uint64_t arg) {
    simfs_fault_t fault = {.kind = (simfs_fault_kind_t)kind, .arg = arg};
    (void)simfs_fault(&fx_data_fs, &fault);
}

uint64_t fx_data_free(void) {
    ports_kfs_t files = simfs_port(&fx_data_fs);
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return 0;
    return free_bytes;
}

void fx_data_room(uint64_t free_bytes) {
    fx_data_fault(SIMFS_FAULT_NO_SPACE, DATA_BYTES - fx_data_free() + free_bytes);
}

void fx_data_room_back(void) {
    fx_data_fault(SIMFS_FAULT_NONE, 0);
}

bool fx_drop_binding(uint16_t kind) {
    for (uint16_t index = 0; index < fx_config.binding_count; index++) {
        if (fx_bindings[index].kind != kind) continue;
        memmove(&fx_bindings[index], &fx_bindings[index + 1u],
                (size_t)(fx_config.binding_count - index - 1u) * sizeof fx_bindings[0]);
        fx_config.binding_count--;
        return true;
    }
    return false;
}

uint64_t fx_push_mark(void) {
    return fx_memory.push_mark;
}
