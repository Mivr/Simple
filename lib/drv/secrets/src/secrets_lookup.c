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
