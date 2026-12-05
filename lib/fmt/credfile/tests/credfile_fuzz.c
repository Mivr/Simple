#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/credfile/credfile.h"

enum { WHY_BYTES = 512, PROBE_BYTES = 72, SEED_COUNT = 21, BIG_ROOM = CREDFILE_BYTES + 1 };

static const char refusal_start[] = "the credentials file is ";
static const char passage_suffix[] = "_TAKEN_HOSTS";
static const char hosts_suffix[] = "_HOSTS";

static const char *const seeds[SEED_COUNT] = {
    "# invented\n\nEXAMPLE_HOST=pos.example.com\nEXAMPLE_TOKEN=fake= key ==\nB2=x",
    "A=1\r\n",
    "A=1\nfake-secret-without-key\n",
    "EXAMPLE_TOKEN=fake-first\nEXAMPLE_TOKEN=fake-second\n",
    "A=1\nEMPTY=\n",
    "lower=fake\n1KEY=v\n=v\n",
    "D1_TOKEN=fake\nD1_TOKEN_HOSTS=api.example.com,b-2.example.net\n",
    "T=fake\nT_HOSTS=a.example,b.example,c.example,d.example,e.example\n",
    "T=fake\nT_HOSTS=a.example,,b.example\n",
    "T=fake\nT_HOSTS=API.example.com:443\n",
    "T=fake\nT_HOSTS=b.example,b.example\n",
    "X_HOSTS=a.example\n",
    "F=fake\nF_HOSTS_HOSTS=a.example\nF_HOSTS=a.example\n",
    "HOSTS=fake\nHOSTS_HOSTS=a.example\nXHOSTS=fake",
    "KEY=fake\nKEY_HOSTS=a..b,0,a-b.c-d,9.9.9.9\n#\n",
    "K0=v\nK1=v\nK2=v\nK0=v\n",
    "V_TAKEN_HOSTS=login.example,api.example\nV_KEY=fake\n",
    "A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=three.example,two.example\n",
    "A_TAKEN_HOSTS=one.example,two.example\nB_TAKEN_HOSTS=one.example,three.example\n",
    "A_TAKEN_HOSTS=one.example,one.example\n",
    "X_TAKEN=fake\nX_TAKEN_HOSTS=a.example,b.example\nY_TAKEN_HOSTS=b.example,a.example\nZ_TAKEN_HOSTS=c.example\n",
};

static credfile fuzz_file;
static char why_memory[WHY_BYTES];
static char big_room[BIG_ROOM];
static bool seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool inside(core_str_t view, core_str_t bytes) {
    return view.len == 0 || (view.ptr >= bytes.ptr && view.len <= bytes.len && view.ptr - bytes.ptr <= (ptrdiff_t)(bytes.len - view.len));
}

static void check_hosts(const credfile *file, core_str_t key, core_str_t bytes) {
    credfile_hosts hosts = credfile_hosts_of(file, key);
    require(hosts.count <= CREDFILE_HOSTS);
    for (uint32_t index = 0; index < CREDFILE_HOSTS; index++) {
        core_str_t host = hosts.host[index];
        require(index < hosts.count ? host.len > 0 && host.len <= CREDFILE_HOST_MAX : host.ptr == NULL);
        require(inside(host, bytes) && memchr(host.ptr == NULL ? "" : host.ptr, ',', host.len) == NULL);
    }
}

static bool ends_with(core_str_t key, const char *suffix) {
    size_t len = strlen(suffix);
    return key.len > len && memcmp(key.ptr + key.len - len, suffix, len) == 0;
}

static void check_line(const credfile *file, const credfile_entry *entry, core_str_t key) {
    core_str_t name = {key.ptr, key.len - (sizeof hosts_suffix - 1u)};
    require(ends_with(key, hosts_suffix) && credfile_value(file, key).ptr == NULL);
    if (entry->kind == CREDFILE_HOST_LINE) {
        require(credfile_value(file, name).ptr != NULL);
        return;
    }
    require(entry->kind == CREDFILE_PASSAGE && ends_with(key, passage_suffix));
    require(credfile_value(file, name).ptr == NULL && credfile_hosts_of(file, name).count == 0);
}

static void check_entry(const credfile *file, const credfile_entry *entry, core_str_t bytes) {
    core_str_t key = {bytes.ptr + entry->key_at, entry->key_len};
    core_str_t value = {bytes.ptr + entry->value_at, entry->value_len};
    require(entry->key_len >= 1 && entry->key_len <= CREDFILE_KEY_MAX);
    require(entry->value_len >= 1 && entry->value_len <= CREDFILE_VALUE_MAX);
    require((size_t)entry->value_at + entry->value_len <= bytes.len && entry->key_at < entry->value_at);
    require(memchr(value.ptr, '\0', value.len) == NULL && memchr(value.ptr, '\r', value.len) == NULL);
    if (entry->kind == CREDFILE_SECRET) {
        core_str_t found = credfile_value(file, key);
        require(found.ptr == value.ptr && found.len == value.len);
        check_hosts(file, key, bytes);
    } else {
        check_line(file, entry, key);
    }
}

static bool shares_host(const credfile_hosts *one, const credfile_hosts *two) {
    for (uint32_t first = 1; first < one->count && first < CREDFILE_HOSTS; first++) {
        for (uint32_t second = 1; second < two->count && second < CREDFILE_HOSTS; second++) {
            if (core_str_eq(one->host[first], two->host[second])) {
                return true;
            }
        }
    }
    return false;
}

static void check_own(const credfile_hosts *own, core_str_t bytes) {
    require(own->count >= 1 && own->count <= CREDFILE_HOSTS);
    for (uint32_t first = 0; first < own->count && first < CREDFILE_HOSTS; first++) {
        core_str_t host = own->host[first];
        require(host.len > 0 && host.len <= CREDFILE_HOST_MAX && inside(host, bytes) && memchr(host.ptr, ',', host.len) == NULL);
        for (uint32_t second = first + 1u; second < own->count && second < CREDFILE_HOSTS; second++) {
            require(!core_str_eq(host, own->host[second]));
        }
    }
}

static uint32_t passage_entries(const credfile *file) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < file->count && index < CREDFILE_KEYS; index++) {
        count += file->entry[index].kind == CREDFILE_PASSAGE ? 1u : 0u;
    }
    return count;
}

static void check_passages(const credfile *file, core_str_t bytes) {
    uint32_t count = passage_entries(file);
    for (uint32_t mine = 0; mine < count; mine++) {
        credfile_hosts own = credfile_passage_at(file, mine);
        check_own(&own, bytes);
        for (uint32_t theirs = mine + 1u; theirs < count; theirs++) {
            credfile_hosts other = credfile_passage_at(file, theirs);
            require(!core_str_eq(own.host[0], other.host[0]) && !shares_host(&own, &other));
        }
    }
    require(credfile_passage_at(file, count).count == 0 && credfile_passage_at(file, UINT32_MAX).count == 0);
}

static void check_refusal(const credfile *file, const core_buf_t *why) {
    core_str_t text = core_buf_str(why);
    require(file->count == 0 && file->bytes == NULL);
    require(core_str_starts_with(text, core_str_from_cstr(refusal_start)));
    for (size_t index = 0; index < text.len; index++) {
        require(text.ptr[index] >= 0x20 && text.ptr[index] <= 0x7E);
    }
}

static void probe(const credfile *file, core_str_t bytes) {
    size_t len = bytes.len < PROBE_BYTES ? bytes.len : PROBE_BYTES;
    core_str_t name;
    if (bytes.ptr == NULL || len == 0) {
        return;
    }
    name = (core_str_t){bytes.ptr + bytes.len - len, len};
    for (size_t cut = 0; cut <= len; cut += 7u) {
        core_str_t part = {name.ptr + cut, len - cut};
        core_str_t found = credfile_value(file, part);
        require(found.ptr == NULL || inside(found, bytes));
        check_hosts(file, part, bytes);
    }
}

static void run_one(core_str_t bytes) {
    core_buf_t why;
    credfile_rc result;
    require(core_buf_init(&why, why_memory, sizeof why_memory));
    result = credfile_parse(&fuzz_file, bytes, &why);
    if (result != CREDFILE_OK) {
        require(result == CREDFILE_E_INVALID || (result == CREDFILE_E_TOO_LARGE && bytes.len > CREDFILE_BYTES));
        check_refusal(&fuzz_file, &why);
        return;
    }
    require(core_buf_len(&why) == 0 && fuzz_file.count <= CREDFILE_KEYS && fuzz_file.bytes == bytes.ptr);
    for (uint32_t index = 0; index < fuzz_file.count; index++) {
        check_entry(&fuzz_file, &fuzz_file.entry[index], bytes);
    }
    check_passages(&fuzz_file, bytes);
    probe(&fuzz_file, bytes);
}

static void run_big_seeds(void) {
    size_t used = 0;
    memset(big_room, 'v', sizeof big_room);
    for (unsigned index = 0; index < CREDFILE_KEYS && used + 8u <= CREDFILE_BYTES; index++) {
        big_room[used] = 'K';
        big_room[used + 1u] = (char)('A' + index % 26u);
        big_room[used + 2u] = (char)('A' + index / 26u);
        big_room[used + 3u] = '=';
        used += 340u;
        big_room[used - 1u] = '\n';
    }
    big_room[used] = '#';
    run_one((core_str_t){big_room, CREDFILE_BYTES});
    run_one((core_str_t){big_room, CREDFILE_BYTES + 1u});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!seeded) {
        for (size_t index = 0; index < SEED_COUNT; index++) {
            run_one(core_str_from_cstr(seeds[index]));
        }
        run_big_seeds();
        seeded = true;
    }
    run_one((core_str_t){(const char *)data, size});
    return 0;
}
