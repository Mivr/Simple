#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/fmt/credfile/credfile.h"
#include "lib/sim/simfs/simfs.h"

enum {
    WORDS_MOST = 24,
    WORD_BYTES = 64,
    SPLIT_BYTE = 0xFF,
    SECRET_FILES = 2,
    SECRET_BYTES = 2 * CREDFILE_BYTES,
    SECRET_STORAGE_BYTES = SECRET_BYTES + 8 * 1024,
    VALUE_SPLIT = 0xFE,
    KEYS = 4,
    RAW_FROM = 0x80,
    VOCABULARY_COUNT = 14
};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

static _Alignas(16) unsigned char secret_storage[SECRET_STORAGE_BYTES];
static simfs_t secret_fs;
static root_memory memory;
static root_world world;
static char word_bytes[WORDS_MOST][WORD_BYTES];
static char *word_list[WORDS_MOST];
static uint32_t lines_said;
static const root_config config = {.program = "demo"};
static const char CREDENTIALS[] = "/etc/demo/credentials";
static const char *const KEY_NAMES[KEYS] = {"ACCESS_ISSUER=https://", "ACCESS_AUDIENCE=", "ACCESS_MODE=",
                                            "ACCESS_READER_CLIENT_ID="};
static char composed[CREDFILE_BYTES];
static const char *const VOCABULARY[VOCABULARY_COUNT] = {
    "demo", "serve", "--dir", "--port", "--origin", "--credentials", "/srv/demo",
    "8080", "0", "65535", "65536", "", "https://app.example", "-x"};

static void require(bool holds) {
    if (!holds) abort();
}

static bool open_place(void *context, uint8_t place, const char *path, ports_kfs_t *files) {
    (void)context;
    require(place == ROOT_PLACE_CREDENTIALS && strcmp(path, "/etc/demo") == 0);
    *files = simfs_port(&secret_fs);
    return true;
}

static void say(void *context, bool error, core_str_t line) {
    (void)context;
    require(error && line.len > 0);
    lines_said++;
}

static bool all_zero(const void *area, size_t len) {
    const unsigned char *bytes = area;
    for (size_t index = 0; index < len; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

static void take_raw(fuzz_bytes *bytes, char *word) {
    size_t used = 0;
    while (bytes->position < bytes->size && bytes->data[bytes->position] != SPLIT_BYTE) {
        uint8_t byte = bytes->data[bytes->position++];
        if (byte == 0 || used + 1u >= WORD_BYTES) return;
        word[used++] = (char)byte;
    }
}

static int take_words(fuzz_bytes *bytes) {
    int count = 0;
    for (uint32_t index = 0; index < WORDS_MOST; index++) memset(word_bytes[index], 0, sizeof word_bytes[index]);
    while (bytes->position < bytes->size && bytes->data[bytes->position] != SPLIT_BYTE && count < WORDS_MOST) {
        uint8_t chosen = bytes->data[bytes->position++];
        word_list[count] = word_bytes[count];
        if (chosen < RAW_FROM) {
            const char *known = VOCABULARY[chosen % VOCABULARY_COUNT];
            memcpy(word_bytes[count], known, strlen(known));
        } else {
            take_raw(bytes, word_bytes[count]);
        }
        count++;
    }
    return count;
}

static void check_args(bool parsed, const root_args *args) {
    if (!parsed) {
        require(all_zero(args, sizeof *args));
        return;
    }
    require(args->dir != NULL && args->dir[0] != '\0' && args->port > 0);
    require(args->origin_count <= ROOT_ORIGINS);
    for (uint8_t index = 0; index < args->origin_count; index++) {
        require(args->origins[index].len > 0 && args->origins[index].len <= ROOT_WORD_MAX);
    }
    require(args->credentials.ptr == NULL || args->credentials.len > 0);
}

static void parse_words(fuzz_bytes *bytes) {
    root_args args;
    root_words given;
    given.words = word_list;
    given.count = take_words(bytes);
    check_args(root_args_parse(&given, &args), &args);
}

static bool printable(core_str_t value, bool may_be_empty) {
    if (value.len == 0) return may_be_empty;
    if (value.len > EDGETOKEN_AUDIENCE_MAX) return false;
    for (size_t index = 0; index < value.len; index++) {
        if (value.ptr[index] < '!' || value.ptr[index] > '~') return false;
    }
    return true;
}

static void check_access(int code) {
    const root_access *access = &memory.access;
    if (code != ROOT_GOING) {
        require(code == ROOT_EXIT_FAILED && lines_said > 0);
        return;
    }
    require(access->edge.issuer.len > 8 && memcmp(access->edge.issuer.ptr, "https://", 8) == 0);
    require(access->edge.audience.len > 0 && access->edge.audience.len <= EDGETOKEN_AUDIENCE_MAX);
    require(access->mode == ROOT_MODE_ENFORCE || access->mode == ROOT_MODE_LOG);
    require(access->host.len > 0 && access->host.len < access->edge.issuer.len);
    require(printable(access->edge.audience, false) && printable(access->edge.reader_client_id, true));
}

static size_t put_text(size_t used, const void *text, size_t len) {
    if (used + len > sizeof composed) return used;
    memcpy(composed + used, text, len);
    return used + len;
}

static size_t put_value(fuzz_bytes *bytes, size_t used, uint32_t key) {
    size_t start = bytes->position;
    while (bytes->position < bytes->size && bytes->data[bytes->position] != VALUE_SPLIT) bytes->position++;
    used = put_text(used, KEY_NAMES[key], strlen(KEY_NAMES[key]));
    used = put_text(used, bytes->data + start, bytes->position - start);
    if (bytes->position < bytes->size) bytes->position++;
    return put_text(used, "\n", 1);
}

static core_str_t compose(fuzz_bytes *bytes) {
    size_t used = 0;
    uint8_t chosen = bytes->data[bytes->position++];
    if ((chosen & 1u) == 0) {
        return (core_str_t){(const char *)bytes->data + bytes->position, bytes->size - bytes->position};
    }
    for (uint32_t key = 0; key < KEYS && bytes->position < bytes->size; key++) {
        if ((chosen >> (key + 1u) & 1u) != 0) used = put_value(bytes, used, key);
    }
    return (core_str_t){composed, used};
}

static void load_credentials(fuzz_bytes *bytes) {
    root_job job = {.world = &world, .memory = &memory, .config = &config};
    ports_kfs_t files = simfs_port(&secret_fs);
    core_str_t text = compose(bytes);
    int code;
    require(simfs_init(&secret_fs, secret_storage, sizeof secret_storage, SECRET_FILES, SECRET_BYTES));
    require(files.ops->replace(files.ctx, core_str_from_cstr("credentials"), text.ptr, text.len, 0600) == PORTS_KFS_OK);
    memset(&memory.args, 0, sizeof memory.args);
    memset(&memory.access, 0, sizeof memory.access);
    memory.args.credentials = core_str_from_cstr(CREDENTIALS);
    lines_said = 0;
    code = root_load(&job);
    if (code == ROOT_GOING) code = root_access_check(&job);
    check_access(code);
    secrets_forget(&memory.store);
    require(all_zero(&memory.store, sizeof memory.store));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    world.open = open_place;
    world.say = say;
    parse_words(&bytes);
    if (bytes.size - bytes.position < 2u) return 0;
    bytes.position++;
    if (bytes.size - bytes.position <= CREDFILE_BYTES) load_credentials(&bytes);
    return 0;
}
