#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/secrets/secrets.h"
#include "lib/drv/secrets/tests/secrets_fuzz_model.h"
#include "lib/sim/simfs/simfs.h"

enum {
    NAMES_MAX = 64,
    HOSTS_MAX = 160,
    VARIANT_ROOM = CREDFILE_HOST_MAX + 8,
    PAIR_NAMES = 10,
    PAIR_HOSTS = 16,
    NAME_HOSTS = 48,
    PASSAGE_HOSTS = CREDFILE_KEYS,
    OPS_MAX = 96,
    DISK_FILES = 2,
    DISK_DATA = 4 * (CREDFILE_BYTES + 64),
    DISK_BYTES = DISK_FILES * 1024 + DISK_DATA,
    WHY_BYTES = 8192,
    OP_BYTES = 3,
    VALUE_ROOM = SECRETS_VALUE_MAX + 200,
    SEED_ROOM = CREDFILE_BYTES + 2048,
    HELD_PER_HOST = SECRETS_KEYS / 2 + SECRETS_TAKEN
};

typedef struct fuzz_pools {
    core_str_t names[NAMES_MAX];
    size_t name_count;
    core_str_t hosts[HOSTS_MAX];
    size_t host_count;
    char variants[HOSTS_MAX][VARIANT_ROOM];
    size_t variant_count;
    core_str_t passage_hosts[PASSAGE_HOSTS];
    size_t passage_count;
} fuzz_pools;

static const char file_name[] = "credentials";
static const char *const fixed_names[] = {"", "A", "HOSTS", "hosts", "SECRET",
                                          "N123456789012345678901234567890123456789012345678901234567890123"};
static const char *const fixed_hosts[] = {"", "example.com", "a", "a\tb", "A.EXAMPLE", "a.example."};

static secrets fuzz_store;
static secrets mirror_store;
static simfs_t fuzz_disk;
static _Alignas(16) unsigned char disk_memory[DISK_BYTES];
static char why_memory[WHY_BYTES];
static fuzz_pools pools;
static char value_room[VALUE_ROOM];
static char seed_room[SEED_ROOM];
static bool started;
static core_str_t loaded_file;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool inside_store(core_str_t view) {
    uintptr_t start = (uintptr_t)view.ptr;
    uintptr_t first = (uintptr_t)&fuzz_store;
    return view.ptr != NULL && start >= first && start + view.len <= first + sizeof fuzz_store;
}

static bool same(core_str_t got, core_str_t want) {
    if (want.ptr == NULL) {
        return got.ptr == NULL && got.len == 0;
    }
    return inside_store(got) && got.len == want.len && memcmp(got.ptr, want.ptr, want.len) == 0;
}

static bool within_file(core_str_t view) {
    uintptr_t start = (uintptr_t)view.ptr;
    uintptr_t first = (uintptr_t)loaded_file.ptr;
    return view.ptr != NULL && loaded_file.ptr != NULL && start >= first && start + view.len <= first + loaded_file.len;
}

static bool same_place(core_str_t got, core_str_t want) {
    if (!same(got, want)) {
        return false;
    }
    if (!within_file(want)) {
        return true;
    }
    return (uintptr_t)got.ptr - (uintptr_t)fuzz_store.bytes == (uintptr_t)want.ptr - (uintptr_t)loaded_file.ptr;
}

static void check_walk(core_str_t host) {
    size_t walked = 0;
    while (walked <= HELD_PER_HOST) {
        core_str_t want = model_for_host_at(host, walked);
        secrets_fuzz_require(same_place(secrets_for_host_at(&fuzz_store, host, (uint16_t)walked), want));
        if (want.ptr == NULL) {
            break;
        }
        walked++;
    }
    secrets_fuzz_require(walked <= HELD_PER_HOST);
    secrets_fuzz_require(secrets_for_host_at(&fuzz_store, host, UINT16_MAX).ptr == NULL);
}

static bool store_zero(void) {
    const unsigned char *bytes = (const unsigned char *)&fuzz_store;
    for (size_t index = 0; index < sizeof fuzz_store; index++) {
        if (bytes[index] != 0) {
            return false;
        }
    }
    return true;
}

static bool zero_from(const void *memory, size_t from, size_t bytes) {
    const unsigned char *cursor = memory;
    for (size_t index = from; index < bytes; index++) {
        if (cursor[index] != 0) {
            return false;
        }
    }
    return true;
}

static void add_name(core_str_t name) {
    if (pools.name_count < NAMES_MAX) {
        pools.names[pools.name_count++] = name;
    }
}

static void add_host(core_str_t host) {
    if (pools.host_count < HOSTS_MAX) {
        pools.hosts[pools.host_count++] = host;
    }
}

static void add_variant(core_str_t lead, core_str_t host, core_str_t tail) {
    char *room;
    if (pools.variant_count >= HOSTS_MAX || lead.len + host.len + tail.len > VARIANT_ROOM) {
        return;
    }
    room = pools.variants[pools.variant_count++];
    memcpy(room, lead.ptr, lead.len);
    memcpy(room + lead.len, host.ptr, host.len);
    memcpy(room + lead.len + host.len, tail.ptr, tail.len);
    add_host((core_str_t){room, lead.len + host.len + tail.len});
}

static void add_upper(core_str_t host) {
    char *room;
    if (pools.variant_count >= HOSTS_MAX || host.len > VARIANT_ROOM) {
        return;
    }
    room = pools.variants[pools.variant_count++];
    for (size_t index = 0; index < host.len; index++) {
        char byte = host.ptr[index];
        room[index] = byte >= 'a' && byte <= 'z' ? (char)(byte - 32) : byte;
    }
    add_host((core_str_t){room, host.len});
}

static void add_host_and_variants(core_str_t host) {
    core_str_t empty = {"", 0};
    add_host(host);
    add_upper(host);
    add_variant(empty, host, core_str_from_cstr("."));
    add_variant(empty, host, core_str_from_cstr(":443"));
    add_variant(core_str_from_cstr("x."), host, empty);
    add_variant(empty, (core_str_t){host.ptr, host.len - 1u}, empty);
}

static void add_hosts_of(core_str_t hosts) {
    size_t start = 0;
    for (size_t index = 0; index <= hosts.len; index++) {
        if (index < hosts.len && hosts.ptr[index] != ',') {
            continue;
        }
        if (index > start) {
            add_host_and_variants((core_str_t){hosts.ptr + start, index - start});
        }
        start = index + 1u;
    }
}

static void add_passage_hosts(core_str_t hosts) {
    size_t start = 0;
    for (size_t index = 0; index <= hosts.len; index++) {
        if (index < hosts.len && hosts.ptr[index] != ',') {
            continue;
        }
        if (pools.passage_count < PASSAGE_HOSTS) {
            pools.passage_hosts[pools.passage_count++] = (core_str_t){hosts.ptr + start, index - start};
        }
        start = index + 1u;
    }
}

static void build_pools(void) {
    memset(&pools, 0, sizeof pools);
    for (size_t index = 0; index < sizeof fixed_names / sizeof fixed_names[0]; index++) {
        add_name(core_str_from_cstr(fixed_names[index]));
    }
    for (size_t index = 0; index < sizeof fixed_hosts / sizeof fixed_hosts[0]; index++) {
        add_host(core_str_from_cstr(fixed_hosts[index]));
    }
    for (size_t index = 0; index < model_view()->count; index++) {
        core_str_t key = model_view()->lines[index].key;
        add_name(key);
        if (model_is_host_line(key)) {
            add_name((core_str_t){key.ptr, key.len - MODEL_SUFFIX_BYTES});
            add_hosts_of(model_view()->lines[index].value);
        }
        if (model_is_passage(key)) {
            add_passage_hosts(model_view()->lines[index].value);
        }
    }
}

static void check_pair(core_str_t name, core_str_t host) {
    secrets_fuzz_require(same(secrets_for_host(&fuzz_store, name, host), model_for_host(name, host)));
    secrets_fuzz_require(same(secrets_taken(&fuzz_store, name, host), model_taken(name, host)));
    secrets_fuzz_require(same(secrets_taken_for_host(&fuzz_store, name, host), model_taken_for(name, host)));
}

static void check_passage_hosts(core_str_t name) {
    for (size_t index = 0; index < pools.passage_count; index++) {
        core_str_t host = pools.passage_hosts[index];
        check_walk(host);
        secrets_fuzz_require(same(secrets_taken_for_host(&fuzz_store, name, host), model_taken_for(name, host)));
    }
}

static void check_name_everywhere(core_str_t name) {
    for (size_t host = 0; host < pools.host_count && host < NAME_HOSTS; host++) {
        secrets_fuzz_require(same(secrets_taken_for_host(&fuzz_store, name, pools.hosts[host]), model_taken_for(name, pools.hosts[host])));
    }
}

static void check_pairs(void) {
    for (size_t host = 0; host < pools.host_count && host < PAIR_HOSTS; host++) {
        check_walk(pools.hosts[host]);
    }
    for (size_t name = 0; name < pools.name_count && name < PAIR_NAMES; name++) {
        secrets_fuzz_require(same(secrets_local(&fuzz_store, pools.names[name]), secrets_model_local(pools.names[name])));
        for (size_t host = 0; host < pools.host_count && host < PAIR_HOSTS; host++) {
            check_pair(pools.names[name], pools.hosts[host]);
        }
    }
}

static bool why_well_formed(core_str_t why, secrets_rc result) {
    static const char refused[] = "the credentials file ";
    static const char unreadable[] = "cannot read the credentials file";
    static const char named[] = "the secret ";
    if (result != SECRETS_OK) {
        return core_str_starts_with(why, core_str_from_cstr(refused)) || core_str_eq(why, core_str_from_cstr(unreadable));
    }
    return why.len == 0 || (core_str_starts_with(why, core_str_from_cstr(named)) && why.ptr[why.len - 1u] == '\n');
}

static void load_and_check(core_str_t file) {
    core_buf_t why;
    ports_kfs_t dir = simfs_port(&fuzz_disk);
    secrets_rc result;
    secrets_fuzz_require(core_buf_init(&why, why_memory, sizeof why_memory));
    secrets_fuzz_require(dir.ops->replace(dir.ctx, core_str_from_cstr(file_name), file.ptr, file.len, 0600) == PORTS_KFS_OK);
    result = secrets_load(&fuzz_store, dir, core_str_from_cstr(file_name), &why);
    secrets_model_clear();
    loaded_file = (core_str_t){NULL, 0};
    secrets_fuzz_require(why_well_formed(core_buf_str(&why), result) && !core_buf_overflow(&why));
    if (result != SECRETS_OK) {
        secrets_fuzz_require(result == SECRETS_E_FILE && store_zero());
    } else {
        model_parse(file);
        model_check_passages();
        loaded_file = file;
        secrets_fuzz_require(fuzz_store.index.count == model_view()->count && zero_from(fuzz_store.bytes, file.len, CREDFILE_BYTES));
        secrets_fuzz_require(zero_from(fuzz_store.slots, 0, sizeof fuzz_store.slots));
    }
    build_pools();
}

static core_str_t value_of(const unsigned char *operation) {
    size_t len = ((size_t)operation[1] * 131u + (size_t)operation[2] * 7u) % (SECRETS_VALUE_MAX + 104u);
    size_t offset = operation[0] % 64u;
    return (core_str_t){value_room + offset, len};
}

static void check_take(core_str_t name, core_str_t host, core_str_t value) {
    secrets_fuzz_require(secrets_take(&fuzz_store, name, host, value) == secrets_model_take(name, host, value));
    check_pair(name, host);
    check_walk(host);
    check_name_everywhere(name);
    check_passage_hosts(name);
}

static bool mirrored(void) {
    core_buf_t why;
    if (!core_buf_init(&why, why_memory, sizeof why_memory)) {
        return false;
    }
    if (secrets_load(&mirror_store, simfs_port(&fuzz_disk), core_str_from_cstr(file_name), &why) != SECRETS_OK) {
        return false;
    }
    for (size_t index = SECRETS_TAKEN; index > 0; index--) {
        const secrets_slot *held = &fuzz_store.slots[index - 1u];
        core_str_t name = {held->name, held->name_len};
        core_str_t host = {held->host, held->host_len};
        if (held->used == 1 && secrets_take(&mirror_store, name, host, (core_str_t){held->value, held->value_len}) != SECRETS_OK) {
            return false;
        }
    }
    return true;
}

static size_t walk_length(const secrets *store, core_str_t host) {
    size_t length = 0;
    while (length <= HELD_PER_HOST && secrets_for_host_at(store, host, (uint16_t)length).ptr != NULL) {
        length++;
    }
    return length;
}

static void compare_orders(core_str_t asked) {
    secrets_fuzz_require(walk_length(&fuzz_store, asked) == walk_length(&mirror_store, asked));
    for (size_t name = 0; name < pools.name_count && name < PAIR_NAMES; name++) {
        core_str_t mine = secrets_taken_for_host(&fuzz_store, pools.names[name], asked);
        core_str_t theirs = secrets_taken_for_host(&mirror_store, pools.names[name], asked);
        secrets_fuzz_require(core_str_eq(mine, theirs) && (mine.ptr == NULL) == (theirs.ptr == NULL));
    }
}

static void check_order(void) {
    if (loaded_file.ptr == NULL) {
        return;
    }
    secrets_fuzz_require(mirrored());
    for (size_t host = 0; host < pools.host_count && host < PAIR_HOSTS; host++) {
        compare_orders(pools.hosts[host]);
    }
    for (size_t host = 0; host < pools.passage_count; host++) {
        compare_orders(pools.passage_hosts[host]);
    }
    secrets_forget(&mirror_store);
}

static void check_take_from_store(core_str_t name, core_str_t host) {
    core_str_t inside = secrets_taken(&fuzz_store, name, host);
    inside = inside.len > 0 ? inside : secrets_local(&fuzz_store, name);
    inside = inside.len > 0 ? inside : secrets_for_host(&fuzz_store, name, host);
    if (inside.len > 0) {
        secrets_fuzz_require(secrets_take(&fuzz_store, name, host, inside) == SECRETS_E_ARG);
    }
    check_pair(name, host);
}

static void forget_and_check(void) {
    secrets_forget(&fuzz_store);
    secrets_fuzz_require(store_zero());
    secrets_model_clear();
    loaded_file = (core_str_t){NULL, 0};
}

static void run_operation(core_str_t file, const unsigned char *operation) {
    core_str_t name = pools.names[operation[1] % pools.name_count];
    core_str_t host = pools.hosts[operation[2] % pools.host_count];
    switch (operation[0] % 8u) {
    case 0:
    case 1:
        check_pair(name, host);
        check_walk(host);
        break;
    case 2:
        secrets_fuzz_require(same(secrets_local(&fuzz_store, name), secrets_model_local(name)));
        break;
    case 3:
    case 4:
        check_take(name, host, value_of(operation));
        break;
    case 5:
        check_take_from_store(name, host);
        break;
    case 6:
        forget_and_check();
        break;
    default:
        load_and_check(file);
    }
}

static void run_case(const unsigned char *data, size_t size) {
    size_t declared = size < 2 ? 0 : (size_t)data[0] | (size_t)data[1] << 8;
    size_t left = size < 2 ? 0 : size - 2u;
    size_t file_len = declared < left ? declared : left;
    core_str_t file = {size < 2 ? NULL : (const char *)data + 2, file_len};
    const unsigned char *operations = size < 2 ? NULL : data + 2 + file_len;
    size_t count = (left - file_len) / OP_BYTES;
    load_and_check(file);
    check_pairs();
    for (size_t index = 0; index < count && index < OPS_MAX; index++) {
        run_operation(file, operations + index * OP_BYTES);
    }
    check_order();
    forget_and_check();
}

static size_t seed_with_script(const char *text, size_t len) {
    size_t used = 2u + len;
    seed_room[0] = (char)(len & 0xFFu);
    seed_room[1] = (char)(len >> 8);
    memcpy(seed_room + 2, text, len);
    for (size_t step = 0; step < 300u && used + OP_BYTES <= SEED_ROOM; step++) {
        seed_room[used++] = (char)(step % 7u + (step % 3u == 0 ? 3u : 0u));
        seed_room[used++] = (char)(step * 7u);
        seed_room[used++] = (char)(step * 13u + 1u);
    }
    return used;
}

static void run_seed_text(const char *text) {
    size_t used = seed_with_script(text, strlen(text));
    run_case((const unsigned char *)seed_room, used);
}

static void run_big_seeds(void) {
    static char big[CREDFILE_BYTES + 1];
    memset(big, '#', sizeof big);
    memcpy(big, "BIG=fake-big-value\nBIG_HOSTS=big.example\n", 40);
    big[40] = '\n';
    run_case((const unsigned char *)seed_room, seed_with_script(big, CREDFILE_BYTES));
    run_case((const unsigned char *)seed_room, seed_with_script(big, CREDFILE_BYTES + 1u));
}

static void run_passage_scenario(void) {
    static const char file[] = "V_KEY=fake-v1\nV_KEY_HOSTS=login.example\nV_TAKEN_HOSTS=login.example,api.example\n"
                               "W_TAKEN_HOSTS=api.example,c.example,login.example\nU_KEY=fake-u-key-2\nU_KEY_HOSTS=e.example\n";
    static const char *const takes[][2] = {{"tok", "login.example"}, {"tok", "other.example"}, {"ses", "api.example"},
                                           {"ses", "c.example"},     {"V_KEY", "d.example"},   {"id", "LOGIN.Example"},
                                           {"id", "api.example"},    {"cut", "c.example"}};
    load_and_check((core_str_t){file, sizeof file - 1u});
    secrets_fuzz_require(pools.passage_count == 5);
    for (size_t index = 0; index < sizeof takes / sizeof takes[0]; index++) {
        check_take(core_str_from_cstr(takes[index][0]), core_str_from_cstr(takes[index][1]), (core_str_t){value_room + index, 12u + index});
    }
    check_pairs();
    check_pair(core_str_from_cstr("U_KEY"), core_str_from_cstr("e.example"));
    check_pair(core_str_from_cstr("V_KEY"), core_str_from_cstr("login.example"));
    check_order();
    forget_and_check();
}

static void start_once(void) {
    static const char *const seeds[] = {
        "ALPHA=fake-alpha-1\nALPHA_HOSTS=api.example.com,b.example\nLOCAL=fake-local\nPIN=4711\nPIN_HOSTS=pos.example\n",
        "B_HOSTS=b.example\nB=fake-b\nC=fake-c\nC_HOSTS=xn--bcher-kva.example,a.b,9.9.9.9,c-d.example\n",
        "T=fake\nT_HOSTS=a.example,b.example,c.example,d.example,e.example\n",
        "V_KEY=fake-v1\nV_KEY_HOSTS=login.example\nV_TAKEN_HOSTS=login.example,api.example\nW_TAKEN_HOSTS=api.example,c.example,login.example\n",
        "A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=three.example,two.example\n",
        "A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=one.example,three.example\n",
        "X_TAKEN=fake-x\nX_TAKEN_HOSTS=a.example,b.example\nS_TAKEN_HOSTS=a.example\n",
        "X_HOSTS=a.example\n", "A=1\r\n", "A=fake\nA=again\n", "T=fake\nT_HOSTS=API.example.com:443\n", "", "#\n\n",
    };
    for (size_t index = 0; index < VALUE_ROOM; index++) {
        value_room[index] = (char)('!' + index % 94u);
    }
    secrets_fuzz_require(simfs_init(&fuzz_disk, disk_memory, sizeof disk_memory, DISK_FILES, DISK_DATA));
    for (size_t index = 0; index < sizeof seeds / sizeof seeds[0]; index++) {
        run_seed_text(seeds[index]);
    }
    run_big_seeds();
    run_passage_scenario();
    started = true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!started) {
        start_once();
    }
    run_case(data, size);
    return 0;
}
