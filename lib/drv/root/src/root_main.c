#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

#include "lib/drv/root/src/root_production.h"
#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"
#include "lib/io/posix_rand/posix_rand.h"

enum { STANDARD_OUT = 1, STANDARD_ERROR = 2, DIRECTORY_MODE = 0700 };

typedef struct root_production {
    root_memory memory;
    root_world world;
    posix_fs_t data;
    posix_fs_t blobs;
    posix_fs_t credentials;
    posix_fs_sys_t credentials_sys;
    posix_clock_t clock;
    plis_t listener;
    root_flock lock;
    root_httpsx transport;
} root_production;

static const char NOT_STARTED[] = "root: cannot start: the clock, the listener or the HTTPS client did not initialise";

static root_production production;
static volatile sig_atomic_t stop_asked;

static void on_signal(int signal_number) {
    stop_asked = 1;
    (void)signal(signal_number, on_signal);
}

static int64_t refuse_mkdir(void *context, const char *path, unsigned mode) {
    (void)context;
    (void)path;
    (void)mode;
    return -1;
}

static posix_fs_t *place_of(root_production *self, uint8_t place, const posix_fs_sys_t **sys) {
    *sys = &posix_fs_sys_libc;
    if (place == ROOT_PLACE_DATA) return &self->data;
    if (place == ROOT_PLACE_BLOBS) return &self->blobs;
    self->credentials_sys = posix_fs_sys_libc;
    self->credentials_sys.mkdir = refuse_mkdir;
    *sys = &self->credentials_sys;
    return &self->credentials;
}

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    root_production *self = context;
    const posix_fs_sys_t *sys = NULL;
    posix_fs_t *opened = place_of(self, place, &sys);
    posix_fs_close(opened);
    if (posix_fs_open(opened, sys, NULL, path, DIRECTORY_MODE) != PORTS_KFS_OK) return false;
    *files = posix_fs_port(opened);
    return true;
}

static void write_all(int descriptor, core_str_t text) {
    size_t done = 0;
    while (done < text.len) {
        ssize_t wrote = write(descriptor, text.ptr + done, text.len - done);
        if (wrote <= 0) return;
        done += (size_t)wrote;
    }
}

static void say_line(void *context, const root_said *said) {
    (void)context;
    write_all(said->error ? STANDARD_ERROR : STANDARD_OUT, said->line);
    write_all(said->error ? STANDARD_ERROR : STANDARD_OUT, (core_str_t){"\n", 1});
}

static bool stopping(void *context) {
    (void)context;
    return stop_asked != 0;
}

static bool production_init(root_production *self) {
    root_world *world = &self->world;
    if (!posix_clock_init_real(&self->clock) || !plis_init_real(&self->listener)) return false;
    world->context = self;
    world->open = open_place;
    world->say = say_line;
    world->stopping = stopping;
    world->mono = posix_clock_port(&self->clock);
    world->wall = posix_wall_port(&self->clock);
    world->random = prand_port();
    world->lock = root_flock_port(&self->lock);
    world->listener = &self->listener;
    if (!root_httpsx_init(&self->transport, &pnet_sys_libc, world->mono, world->wall)) return false;
    world->transport = root_httpsx_transport(&self->transport);
    return true;
}

int32_t root_main(const root_config *config, int32_t count, char **words) {
    root_words given = {.count = count, .words = words};
    if (!production_init(&production)) {
        root_said said = {.line = core_str_from_cstr(NOT_STARTED), .error = true};
        say_line(NULL, &said);
        return ROOT_EXIT_FAILED;
    }
    stop_asked = 0;
    (void)signal(SIGTERM, on_signal);
    (void)signal(SIGINT, on_signal);
    return root_run(&production.world, &production.memory, config, &given);
}
