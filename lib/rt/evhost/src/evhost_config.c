#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhost/src/evhost_internal.h"

enum { NAME_CONTROL_BELOW = 0x20, NAME_DELETE = 0x7f };

static bool aligned(const void *pointer) {
    return pointer != NULL && (uintptr_t)pointer % EVHOST_ALIGN == 0;
}

static bool files_hold(const ports_kfs_ops_t *ops) {
    if (ops == NULL) return false;
    if (ops->read_all == NULL || ops->read_at == NULL || ops->truncate == NULL || ops->replace == NULL) return false;
    return ops->append_sync != NULL && ops->list != NULL && ops->remove != NULL && ops->free_bytes != NULL;
}

static bool ports_hold(const evhost_config *config) {
    const ports_lock_ops_t *lock = config->lock.ops;
    if (!files_hold(config->files.ops) || lock == NULL) return false;
    if (lock->acquire == NULL || lock->release == NULL || lock->held == NULL) return false;
    if (config->wall.ops == NULL || config->wall.ops->now_utc == NULL) return false;
    return config->random.ops != NULL && config->random.ops->fill != NULL;
}

static bool name_byte_holds(unsigned char byte) {
    return byte >= NAME_CONTROL_BELOW && byte != NAME_DELETE && byte != '/';
}

static bool name_holds(core_str_t name) {
    if (name.ptr == NULL || name.len == 0 || name.len > RAWFILE_MAX_NAME_BYTES || name.ptr[0] == '.') return false;
    for (size_t index = 0; index < name.len; index++) {
        if (!name_byte_holds((unsigned char)name.ptr[index])) return false;
    }
    return true;
}

static bool table_holds(const void *table, uint32_t cap) {
    return (table == NULL && cap == 0) || aligned(table);
}

static bool tables_hold(const evplan_tables *tables) {
    if (!table_holds(tables->kinds, tables->kind_cap) || !table_holds(tables->refs, tables->ref_cap)) return false;
    return table_holds(tables->instances, tables->instance_cap);
}

static bool scratch_holds(const evhost_config *config) {
    if (config->scratch == NULL && config->scratch_bytes > 0) return false;
    if (config->scratch != NULL && !aligned(config->scratch)) return false;
    return config->scratch_bytes >= evhost_largest_scratch(config->application);
}

static bool tables_fit(const evhost_config *config) {
    evplan_counts counts;
    if (!evplan_need(config->application, &counts)) return false;
    if (config->tables.kind_cap < counts.kinds || config->tables.ref_cap < counts.refs) return false;
    return config->tables.instance_cap >= counts.instances;
}

static bool parts_hold(const evhost_config *config) {
    if (config->outlet.deliver == NULL || config->guard == NULL || !ports_hold(config)) return false;
    if (!name_holds(config->file_name) || !tables_hold(&config->tables) || !scratch_holds(config)) return false;
    return aligned(config->memory.bytes) && evhost_waits_listed(config);
}

evhost_rc evhost_config_check(const evhost_config *config) {
    size_t need = evhost_memory_bytes(config);
    if (need == 0 || !parts_hold(config)) return EVHOST_ARG;
    if (config->memory.size < need || !tables_fit(config)) return EVHOST_MEMORY;
    return EVHOST_OK;
}
