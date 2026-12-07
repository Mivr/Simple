#include <stdint.h>
#include <string.h>

#include "lib/drv/secrets/tests/secrets_kit.h"
#include "lib/sim/simfs/simfs.h"

enum { KIT_FILES = 4, KIT_DATA = 4 * KIT_ROOM, KIT_DISK = KIT_FILES * 1024 + KIT_DATA };

const char kit_file_name[] = "credentials";

static secrets kit_secrets;
static char kit_why_memory[KIT_WHY_BYTES];
static core_buf_t kit_why_buf;
static char kit_room_memory[KIT_ROOM];
static simfs_t kit_disk;
static _Alignas(16) unsigned char kit_disk_memory[KIT_DISK];
static bool kit_disk_ready;

secrets *kit_store(void) { return &kit_secrets; }

core_buf_t *kit_why(void) { return &kit_why_buf; }

char *kit_room(void) { return kit_room_memory; }

ports_kfs_t kit_dir(void) {
    if (!kit_disk_ready) {
        kit_disk_ready = simfs_init(&kit_disk, kit_disk_memory, sizeof kit_disk_memory, KIT_FILES, KIT_DATA);
    }
    return simfs_port(&kit_disk);
}

bool kit_reset_why(size_t capacity) {
    return capacity <= sizeof kit_why_memory && core_buf_init(&kit_why_buf, kit_why_memory, capacity);
}

bool kit_write(const char *bytes, size_t len) {
    ports_kfs_t dir = kit_dir();
    return kit_disk_ready && dir.ops->replace(dir.ctx, core_str_from_cstr(kit_file_name), bytes, len, 0600) == PORTS_KFS_OK;
}

secrets_rc kit_load_named(core_str_t name) {
    if (!kit_reset_why(sizeof kit_why_memory)) {
        return SECRETS_E_ARG;
    }
    return secrets_load(&kit_secrets, kit_dir(), name, &kit_why_buf);
}

secrets_rc kit_load_bytes(const char *bytes, size_t len) {
    if (!kit_write(bytes, len)) {
        return SECRETS_E_ARG;
    }
    return kit_load_named(core_str_from_cstr(kit_file_name));
}

secrets_rc kit_load(const char *text) { return kit_load_bytes(text, strlen(text)); }

core_str_t kit_view(const char *text) { return core_str_from_cstr(text); }

bool kit_inside_store(core_str_t got) {
    uintptr_t start = (uintptr_t)got.ptr;
    uintptr_t first = (uintptr_t)&kit_secrets;
    return got.ptr != NULL && start >= first && start + got.len <= first + sizeof kit_secrets;
}

bool kit_is(core_str_t got, const char *want) { return kit_inside_store(got) && core_str_eq(got, kit_view(want)); }

bool kit_empty(core_str_t got) { return got.ptr == NULL && got.len == 0; }

bool kit_why_is(const char *want) { return core_str_eq(core_buf_str(&kit_why_buf), kit_view(want)); }

bool kit_why_hides(const char *secret) { return core_str_find(core_buf_str(&kit_why_buf), kit_view(secret)) == CORE_NPOS; }

bool kit_why_printable(void) {
    core_str_t why = core_buf_str(&kit_why_buf);
    for (size_t index = 0; index < why.len; index++) {
        unsigned char byte = (unsigned char)why.ptr[index];
        if ((byte < 0x20 || byte > 0x7E) && byte != '\n') {
            return false;
        }
    }
    return true;
}

bool kit_store_holds_bytes(core_str_t needle) {
    core_str_t whole = {(const char *)&kit_secrets, sizeof kit_secrets};
    return needle.len > 0 && core_str_find(whole, needle) != CORE_NPOS;
}

bool kit_store_holds(const char *needle) { return kit_store_holds_bytes(kit_view(needle)); }

bool kit_store_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&kit_secrets;
    for (size_t index = 0; index < sizeof kit_secrets; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

core_str_t kit_for_host(const char *name, const char *host) {
    return secrets_for_host(&kit_secrets, kit_view(name), kit_view(host));
}

core_str_t kit_local(const char *name) { return secrets_local(&kit_secrets, kit_view(name)); }

core_str_t kit_taken(const char *name, const char *host) {
    return secrets_taken(&kit_secrets, kit_view(name), kit_view(host));
}

core_str_t kit_taken_for(const char *name, const char *host) {
    return secrets_taken_for_host(&kit_secrets, kit_view(name), kit_view(host));
}

secrets_rc secrets_kit_take(const char *name, const char *host, const char *value) {
    return secrets_take(&kit_secrets, kit_view(name), kit_view(host), kit_view(value));
}

core_str_t secrets_kit_walk(const char *host, uint16_t position) {
    return secrets_for_host_at(&kit_secrets, kit_view(host), position);
}

bool kit_walk_is(const char *host, const char *const *values) {
    uint16_t position = 0;
    while (values[position] != NULL) {
        if (!kit_is(secrets_kit_walk(host, position), values[position])) {
            return false;
        }
        position++;
    }
    return kit_empty(secrets_kit_walk(host, position));
}
