#include <string.h>

#include "lib/fmt/credfile/tests/credkit.h"

static credfile kit_file;
static char kit_room[CREDKIT_ROOM];
static char kit_why_memory[CREDKIT_WHY_BYTES];
static core_buf_t kit_why;
static char kit_joined[CREDKIT_WHY_BYTES];

credfile_rc credkit_load_bytes(const char *bytes, size_t len) {
    if (len > sizeof kit_room || !core_buf_init(&kit_why, kit_why_memory, sizeof kit_why_memory)) {
        return CREDFILE_E_ARG;
    }
    if (bytes != kit_room) {
        memset(kit_room, 0, sizeof kit_room);
        memcpy(kit_room, bytes, len);
    }
    return credfile_parse(&kit_file, (core_str_t){kit_room, len}, &kit_why);
}

credfile_rc credkit_load(const char *text) { return credkit_load_bytes(text, strlen(text)); }

char *credkit_room(void) { return kit_room; }

const credfile *credkit_file(void) { return &kit_file; }

credfile *credkit_file_to_change(void) { return &kit_file; }

core_buf_t *credkit_why(void) { return &kit_why; }

core_str_t credkit_value(const char *name) { return credfile_value(&kit_file, core_str_from_cstr(name)); }

bool credkit_value_is(const char *name, const char *want) {
    core_str_t value = credkit_value(name);
    bool inside = value.ptr != NULL && value.ptr >= kit_room && value.ptr + value.len <= kit_room + sizeof kit_room;
    return inside && core_str_eq(value, core_str_from_cstr(want));
}

bool credkit_missing(const char *name) {
    core_str_t value = credkit_value(name);
    return value.ptr == NULL && value.len == 0;
}

bool credkit_why_is(const char *want) { return core_str_eq(core_buf_str(&kit_why), core_str_from_cstr(want)); }

bool credkit_why_hides(const char *secret) {
    return core_str_find(core_buf_str(&kit_why), core_str_from_cstr(secret)) == CORE_NPOS;
}

bool credkit_why_printable(void) {
    core_str_t why = core_buf_str(&kit_why);
    for (size_t index = 0; index < why.len; index++) {
        if (why.ptr[index] < 0x20 || why.ptr[index] > 0x7E) {
            return false;
        }
    }
    return true;
}

credfile_hosts credkit_hosts(const char *name) { return credfile_hosts_of(&kit_file, core_str_from_cstr(name)); }

static bool joined_is(credfile_hosts hosts, const char *joined) {
    core_buf_t built;
    if (!core_buf_init(&built, kit_joined, sizeof kit_joined)) {
        return false;
    }
    for (uint32_t index = 0; index < hosts.count && index < CREDFILE_HOSTS; index++) {
        if (index > 0) {
            core_buf_put_char(&built, ',');
        }
        core_buf_put_str(&built, hosts.host[index]);
    }
    return !core_buf_overflow(&built) && core_str_eq(core_buf_str(&built), core_str_from_cstr(joined));
}

bool credkit_hosts_are(const char *name, const char *joined) { return joined_is(credkit_hosts(name), joined); }

bool credkit_passage_is(uint32_t position, const char *joined) {
    return joined_is(credfile_passage_at(&kit_file, position), joined);
}

static bool index_empty(void) {
    static const credfile empty;
    return memcmp(&kit_file, &empty, sizeof empty) == 0;
}

const char *credkit_refusal_fault(const credkit_refusal *refusal) {
    if (credkit_load(refusal->text) != CREDFILE_E_INVALID) {
        return "accepted";
    }
    if (!credkit_why_is(refusal->why)) {
        return "another text";
    }
    if (!credkit_why_hides(refusal->hidden) || !credkit_why_printable()) {
        return "a value in the text";
    }
    return index_empty() ? NULL : "an index left behind";
}

size_t credkit_put_keys(char *room, size_t count, const char *line_tail) {
    core_buf_t built;
    if (!core_buf_init(&built, room, CREDKIT_ROOM)) {
        return 0;
    }
    for (size_t index = 0; index < count; index++) {
        core_buf_put_char(&built, 'K');
        core_buf_put_u64(&built, index);
        core_buf_put_str(&built, core_str_from_cstr(line_tail));
    }
    return core_buf_overflow(&built) ? 0 : core_buf_len(&built);
}
