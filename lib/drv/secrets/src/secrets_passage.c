#include "lib/drv/secrets/src/secrets_internal.h"

static bool passes_to(const credfile_hosts *hosts, core_str_t host) {
    for (uint32_t position = 1; position < hosts->count && position < CREDFILE_HOSTS; position++) {
        if (secrets_same_host(host, hosts->host[position])) {
            return true;
        }
    }
    return false;
}

core_str_t secrets_giver(const secrets *store, core_str_t host) {
    for (uint32_t position = 0; position < CREDFILE_KEYS; position++) {
        credfile_hosts hosts = credfile_passage_at(&store->index, position);
        if (hosts.count == 0) {
            break;
        }
        if (passes_to(&hosts, host)) {
            return hosts.host[0];
        }
    }
    return secrets_none();
}

core_str_t secrets_taken_for_host(const secrets *store, core_str_t name, core_str_t host) {
    core_str_t value = secrets_taken(store, name, host);
    core_str_t giver;
    if (value.len > 0 || store == NULL || !secrets_view_ok(host) || host.len == 0) {
        return value;
    }
    giver = secrets_giver(store, host);
    return giver.len == 0 ? secrets_none() : secrets_taken(store, name, giver);
}
