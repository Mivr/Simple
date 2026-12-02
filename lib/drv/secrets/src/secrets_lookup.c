#include "lib/drv/secrets/src/secrets_internal.h"

core_str_t secrets_local(const secrets *store, core_str_t name) {
    if (store == NULL || !secrets_view_ok(name) || name.len == 0) {
        return secrets_none();
    }
    if (credfile_hosts_of(&store->index, name).count != 0) {
        return secrets_none();
    }
    return credfile_value(&store->index, name);
}

core_str_t secrets_for_host(const secrets *store, core_str_t name, core_str_t host) {
    credfile_hosts hosts;
    if (store == NULL || !secrets_view_ok(name) || name.len == 0 || !secrets_view_ok(host)) {
        return secrets_none();
    }
    hosts = credfile_hosts_of(&store->index, name);
    for (uint32_t position = 0; position < hosts.count && position < CREDFILE_HOSTS; position++) {
        if (secrets_same_host(host, hosts.host[position])) {
            return credfile_value(&store->index, name);
        }
    }
    return secrets_none();
}

static core_str_t bound_value(const secrets *store, const credfile_entry *entry, core_str_t host) {
    if (entry->kind != CREDFILE_SECRET) {
        return secrets_none();
    }
    return secrets_for_host(store, (core_str_t){store->index.bytes + entry->key_at, entry->key_len}, host);
}

static core_str_t configured_at(const secrets *store, core_str_t host, uint32_t *left) {
    for (uint32_t entry = 0; entry < store->index.count && entry < CREDFILE_KEYS; entry++) {
        core_str_t value = bound_value(store, &store->index.entry[entry], host);
        if (value.len == 0) {
            continue;
        }
        if (*left == 0) {
            return value;
        }
        (*left)--;
    }
    return secrets_none();
}

core_str_t secrets_for_host_at(const secrets *store, core_str_t host, uint16_t position) {
    uint32_t left = position;
    core_str_t value;
    if (store == NULL || !secrets_view_ok(host) || host.len == 0) {
        return secrets_none();
    }
    value = configured_at(store, host, &left);
    return value.len > 0 ? value : secrets_taken_at(store, host, left);
}
