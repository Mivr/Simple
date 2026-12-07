#include <stdlib.h>
#include <string.h>

#include "lib/drv/secrets/tests/secrets_fuzz_model.h"

static model_file model;
static model_slot model_slots[SECRETS_TAKEN];

const model_file *model_view(void) { return &model; }

void secrets_model_clear(void) {
    memset(&model, 0, sizeof model);
    memset(model_slots, 0, sizeof model_slots);
}

void secrets_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static core_str_t nothing(void) { return (core_str_t){NULL, 0}; }

static unsigned char folded(char byte) {
    unsigned char value = (unsigned char)byte;
    return value >= 'A' && value <= 'Z' ? (unsigned char)(value + 32u) : value;
}

static bool folded_equal(core_str_t one, core_str_t two) {
    if (one.len == 0 || one.len != two.len) {
        return false;
    }
    for (size_t index = 0; index < one.len; index++) {
        if (folded(one.ptr[index]) != folded(two.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool model_is_host_line(core_str_t key) {
    return key.len > MODEL_SUFFIX_BYTES && memcmp(key.ptr + key.len - MODEL_SUFFIX_BYTES, "_HOSTS", MODEL_SUFFIX_BYTES) == 0;
}

static bool host_line_of(core_str_t key, core_str_t name) {
    return model_is_host_line(key) && key.len - MODEL_SUFFIX_BYTES == name.len && memcmp(key.ptr, name.ptr, name.len) == 0;
}

static void model_take_line(core_str_t line) {
    const char *equals;
    size_t key_len;
    if (line.len == 0 || line.ptr[0] == '#') {
        return;
    }
    equals = memchr(line.ptr, '=', line.len);
    secrets_fuzz_require(equals != NULL && model.count < CREDFILE_KEYS);
    key_len = (size_t)(equals - line.ptr);
    model.lines[model.count].key = (core_str_t){line.ptr, key_len};
    model.lines[model.count].value = (core_str_t){equals + 1, line.len - key_len - 1u};
    model.count++;
}

void model_parse(core_str_t bytes) {
    size_t start = 0;
    while (start < bytes.len) {
        const char *feed = memchr(bytes.ptr + start, '\n', bytes.len - start);
        size_t end = feed == NULL ? bytes.len : (size_t)(feed - bytes.ptr);
        model_take_line((core_str_t){bytes.ptr + start, end - start});
        start = end + 1u;
    }
}

static core_str_t model_value(core_str_t name) {
    for (size_t index = 0; index < model.count; index++) {
        core_str_t key = model.lines[index].key;
        if (!model_is_host_line(key) && name.len > 0 && core_str_eq(key, name)) {
            return model.lines[index].value;
        }
    }
    return nothing();
}

static bool piece_binds(core_str_t hosts, core_str_t host) {
    size_t start = 0;
    for (size_t index = 0; index <= hosts.len; index++) {
        if (index < hosts.len && hosts.ptr[index] != ',') {
            continue;
        }
        if (folded_equal(host, (core_str_t){hosts.ptr + start, index - start})) {
            return true;
        }
        start = index + 1u;
    }
    return false;
}

static int model_hosts_line(core_str_t name) {
    for (size_t index = 0; index < model.count; index++) {
        if (name.len > 0 && host_line_of(model.lines[index].key, name)) {
            return (int)index;
        }
    }
    return -1;
}

core_str_t model_for_host(core_str_t name, core_str_t host) {
    int line = model_hosts_line(name);
    if (line < 0 || !piece_binds(model.lines[line].value, host)) {
        return nothing();
    }
    return model_value(name);
}

core_str_t secrets_model_local(core_str_t name) { return model_hosts_line(name) >= 0 ? nothing() : model_value(name); }

static bool printable(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte < 0x21 || byte > 0x7E) {
            return false;
        }
    }
    return true;
}

static secrets_rc model_take_check(core_str_t name, core_str_t host, core_str_t value) {
    if (name.len == 0 || host.len == 0 || value.len == 0) {
        return SECRETS_E_ARG;
    }
    if (name.len > SECRETS_NAME_MAX || host.len > CREDFILE_HOST_MAX || value.len > SECRETS_VALUE_MAX) {
        return SECRETS_E_TOO_LONG;
    }
    return printable(host) ? SECRETS_OK : SECRETS_E_ARG;
}

static size_t model_slot_of(core_str_t name, core_str_t host) {
    for (size_t index = 0; index < SECRETS_TAKEN; index++) {
        const model_slot *slot = &model_slots[index];
        core_str_t slot_name = {slot->name, slot->name_len};
        if (slot->used && core_str_eq(slot_name, name) && folded_equal(host, (core_str_t){slot->host, slot->host_len})) {
            return index;
        }
    }
    return SECRETS_TAKEN;
}

static size_t model_free_slot(void) {
    for (size_t index = 0; index < SECRETS_TAKEN; index++) {
        if (!model_slots[index].used) {
            return index;
        }
    }
    return SECRETS_TAKEN;
}

static void model_fill(model_slot *slot, core_str_t name, core_str_t host, core_str_t value) {
    memcpy(slot->name, name.ptr, name.len);
    memcpy(slot->host, host.ptr, host.len);
    memcpy(slot->value, value.ptr, value.len);
    slot->name_len = name.len;
    slot->host_len = host.len;
    slot->value_len = value.len;
    slot->used = true;
}

secrets_rc secrets_model_take(core_str_t name, core_str_t host, core_str_t value) {
    secrets_rc result = model_take_check(name, host, value);
    size_t position = model_slot_of(name, host);
    if (result != SECRETS_OK) {
        return result;
    }
    position = position == SECRETS_TAKEN ? model_free_slot() : position;
    if (position == SECRETS_TAKEN) {
        return SECRETS_E_FULL;
    }
    model_fill(&model_slots[position], name, host, value);
    return SECRETS_OK;
}

core_str_t model_taken(core_str_t name, core_str_t host) {
    size_t position = model_slot_of(name, host);
    if (position == SECRETS_TAKEN) {
        return nothing();
    }
    return (core_str_t){model_slots[position].value, model_slots[position].value_len};
}

static core_str_t configured_at(core_str_t host, size_t *left) {
    for (size_t index = 0; index < model.count; index++) {
        core_str_t key = model.lines[index].key;
        if (model_is_host_line(key) || model_for_host(key, host).ptr == NULL) {
            continue;
        }
        if (*left == 0) {
            return model.lines[index].value;
        }
        (*left)--;
    }
    return nothing();
}

static core_str_t piece_at(core_str_t hosts, size_t wanted) {
    size_t start = 0;
    size_t piece = 0;
    for (size_t index = 0; index <= hosts.len; index++) {
        if (index < hosts.len && hosts.ptr[index] != ',') {
            continue;
        }
        if (piece++ == wanted) {
            return (core_str_t){hosts.ptr + start, index - start};
        }
        start = index + 1u;
    }
    return nothing();
}

bool model_is_passage(core_str_t key) {
    static const char suffix[] = "_TAKEN_HOSTS";
    size_t len = sizeof suffix - 1u;
    if (key.len <= len || memcmp(key.ptr + key.len - len, suffix, len) != 0) {
        return false;
    }
    return model_value((core_str_t){key.ptr, key.len - MODEL_SUFFIX_BYTES}).ptr == NULL;
}

static bool passes_to(core_str_t hosts, core_str_t host) {
    for (size_t piece = 1; piece < SECRETS_HOSTS; piece++) {
        if (folded_equal(host, piece_at(hosts, piece))) {
            return true;
        }
    }
    return false;
}

static core_str_t model_giver(core_str_t host) {
    for (size_t index = 0; index < model.count; index++) {
        if (model_is_passage(model.lines[index].key) && passes_to(model.lines[index].value, host)) {
            return piece_at(model.lines[index].value, 0);
        }
    }
    return nothing();
}

core_str_t model_taken_for(core_str_t name, core_str_t host) {
    core_str_t own = model_taken(name, host);
    core_str_t giver = model_giver(host);
    if (own.ptr != NULL || giver.ptr == NULL) {
        return own;
    }
    return model_taken(name, giver);
}

static bool apart(core_str_t one, core_str_t two) {
    for (size_t first = 1; first < SECRETS_HOSTS; first++) {
        if (piece_at(one, first).ptr != NULL && passes_to(two, piece_at(one, first))) {
            return false;
        }
    }
    return !core_str_eq(piece_at(one, 0), piece_at(two, 0));
}

void model_check_passages(void) {
    for (size_t index = 0; index < model.count; index++) {
        if (!model_is_passage(model.lines[index].key)) {
            continue;
        }
        secrets_fuzz_require(!passes_to(model.lines[index].value, piece_at(model.lines[index].value, 0)));
        for (size_t later = index + 1u; later < model.count; later++) {
            secrets_fuzz_require(!model_is_passage(model.lines[later].key) || apart(model.lines[index].value, model.lines[later].value));
        }
    }
}

static bool walked(const model_slot *slot, core_str_t host, core_str_t giver) {
    core_str_t from = {slot->host, slot->host_len};
    if (!slot->used) {
        return false;
    }
    if (folded_equal(host, from)) {
        return true;
    }
    return giver.ptr != NULL && folded_equal(giver, from) && model_taken((core_str_t){slot->name, slot->name_len}, host).ptr == NULL;
}

static core_str_t taken_at(core_str_t host, size_t left) {
    core_str_t giver = model_giver(host);
    for (size_t index = 0; index < SECRETS_TAKEN; index++) {
        const model_slot *slot = &model_slots[index];
        if (!walked(slot, host, giver)) {
            continue;
        }
        if (left == 0) {
            return (core_str_t){slot->value, slot->value_len};
        }
        left--;
    }
    return nothing();
}

core_str_t model_for_host_at(core_str_t host, size_t position) {
    size_t left = position;
    core_str_t value = configured_at(host, &left);
    return value.ptr != NULL ? value : taken_at(host, left);
}
