#include <string.h>

#include "lib/fmt/credfile/src/credfile_internal.h"

static const char hosts_suffix[] = "_HOSTS";

enum { HOSTS_SUFFIX_BYTES = sizeof hosts_suffix - 1 };

static bool host_byte_ok(char byte) {
    return (byte >= 'a' && byte <= 'z') || (byte >= '0' && byte <= '9') || byte == '.' || byte == '-';
}

static bool host_edge_ok(char byte) { return byte != '.' && byte != '-'; }

static bool host_name_ok(core_str_t name) {
    if (name.len > CREDFILE_HOST_MAX || !host_edge_ok(name.ptr[0]) || !host_edge_ok(name.ptr[name.len - 1])) {
        return false;
    }
    for (size_t index = 0; index < name.len; index++) {
        if (!host_byte_ok(name.ptr[index])) {
            return false;
        }
    }
    return true;
}

bool credfile_split_hosts(core_str_t value, credfile_hosts *hosts) {
    size_t start = 0;
    memset(hosts, 0, sizeof *hosts);
    for (size_t index = 0; index <= value.len; index++) {
        if (index < value.len && value.ptr[index] != ',') {
            continue;
        }
        if (hosts->count == CREDFILE_HOSTS) {
            memset(hosts, 0, sizeof *hosts);
            return false;
        }
        hosts->host[hosts->count++] = (core_str_t){value.ptr + start, index - start};
        start = index + 1u;
    }
    return true;
}

static bool seen_before(const credfile_hosts *hosts, uint32_t index) {
    for (uint32_t before = 0; before < index; before++) {
        if (core_str_eq(hosts->host[before], hosts->host[index])) {
            return true;
        }
    }
    return false;
}

static bool host_fine(const credfile_hosts *hosts, uint32_t index, credfile_why *reason) {
    if (hosts->host[index].len == 0) {
        *reason = CREDFILE_WHY_HOST_EMPTY;
    } else if (!host_name_ok(hosts->host[index])) {
        *reason = CREDFILE_WHY_HOST_BAD;
    } else if (seen_before(hosts, index)) {
        *reason = CREDFILE_WHY_HOST_TWICE;
    } else {
        return true;
    }
    return false;
}

bool credfile_names_hosts(core_str_t key) {
    core_str_t suffix = {hosts_suffix, HOSTS_SUFFIX_BYTES};
    return key.len > HOSTS_SUFFIX_BYTES &&
           core_str_eq((core_str_t){key.ptr + key.len - HOSTS_SUFFIX_BYTES, HOSTS_SUFFIX_BYTES}, suffix);
}

bool credfile_hosts_ok(core_str_t value, credfile_why *reason) {
    credfile_hosts hosts;
    if (!credfile_split_hosts(value, &hosts)) {
        *reason = CREDFILE_WHY_HOSTS_MORE;
        return false;
    }
    for (uint32_t index = 0; index < hosts.count; index++) {
        if (!host_fine(&hosts, index, reason)) {
            return false;
        }
    }
    return true;
}

static bool binds_secret(const credfile *file, const credfile_entry *entry) {
    core_str_t key = credfile_key(file, entry);
    size_t index = credfile_find(file, (core_str_t){key.ptr, key.len - HOSTS_SUFFIX_BYTES});
    return index != CREDFILE_NONE && file->entry[index].kind == CREDFILE_SECRET;
}

static bool unbound_line_fits(credfile *file, size_t index, credfile_why *reason) {
    credfile_entry *entry = &file->entry[index];
    if (!credfile_names_passage(credfile_key(file, entry))) {
        *reason = CREDFILE_WHY_UNBOUND;
        return false;
    }
    entry->kind = CREDFILE_PASSAGE;
    return credfile_passage_fits(file, index, reason);
}

bool credfile_bindings_ok(credfile *file, core_buf_t *why) {
    for (size_t index = 0; index < file->count; index++) {
        const credfile_entry *entry = &file->entry[index];
        credfile_why reason = CREDFILE_WHY_UNBOUND;
        if (entry->kind == CREDFILE_HOST_LINE && !binds_secret(file, entry) && !unbound_line_fits(file, index, &reason)) {
            credfile_place place = {entry->line, credfile_key(file, entry)};
            credfile_refuse(why, &place, reason);
            return false;
        }
    }
    return true;
}

static size_t find_host_line(const credfile *file, core_str_t name) {
    for (size_t index = 0; index < file->count; index++) {
        const credfile_entry *entry = &file->entry[index];
        core_str_t key = credfile_key(file, entry);
        if (entry->kind == CREDFILE_HOST_LINE && key.len - HOSTS_SUFFIX_BYTES == name.len &&
            memcmp(key.ptr, name.ptr, name.len) == 0) {
            return index;
        }
    }
    return CREDFILE_NONE;
}

credfile_hosts credfile_hosts_of(const credfile *file, core_str_t name) {
    credfile_hosts hosts;
    size_t index;
    memset(&hosts, 0, sizeof hosts);
    if (file == NULL || name.ptr == NULL || name.len == 0 || file->count > CREDFILE_KEYS) {
        return hosts;
    }
    index = find_host_line(file, name);
    if (index == CREDFILE_NONE || !credfile_split_hosts(credfile_entry_value(file, &file->entry[index]), &hosts)) {
        memset(&hosts, 0, sizeof hosts);
    }
    return hosts;
}
