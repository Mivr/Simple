#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"

typedef enum { SWEEP_MORE = 0, SWEEP_DONE, SWEEP_FAILED } sweep_rc;

static const char SWEEP_FROM[] = "part";

static bool files_valid(ports_kfs_t files) {
    const ports_kfs_ops_t *ops = files.ops;
    if (ops == NULL || ops->read_all == NULL || ops->read_at == NULL) return false;
    if (ops->replace == NULL || ops->append_sync == NULL || ops->list == NULL) return false;
    return ops->remove != NULL && ops->free_bytes != NULL;
}

static bool row_uses(const blobs_kinds *row, uint16_t kind) {
    if (row->stored_kind == kind) return true;
    return !row->stored_only && (row->part_kind == kind || row->close_kind == kind);
}

static bool rows_clash(const blobs_kinds *earlier, const blobs_kinds *row) {
    if (earlier->system != row->system) return false;
    if (row_uses(earlier, row->stored_kind)) return true;
    return !row->stored_only && (row_uses(earlier, row->part_kind) || row_uses(earlier, row->close_kind));
}

static bool writes_apart(const blobs_kinds *row) {
    if (row->stored_only) return true;
    if (row->part_kind == row->close_kind) return false;
    return row->stored_kind != row->part_kind && row->stored_kind != row->close_kind;
}

static bool row_valid(const blobs_config *config, uint16_t index) {
    const blobs_kinds *row = &config->kinds[index];
    if (row->system >= EV_MAX_SYSTEMS || !writes_apart(row)) return false;
    for (uint16_t earlier = 0; earlier < index; earlier++) {
        if (rows_clash(&config->kinds[earlier], row)) return false;
    }
    return true;
}

static bool config_valid(const blobs_config *config) {
    if (config == NULL || config->host == NULL || config->windows == NULL) return false;
    if (!files_valid(config->files) || config->kinds == NULL) return false;
    if (config->kind_count == 0 || config->kind_count > BLOBS_KINDS) return false;
    for (uint16_t index = 0; index < config->kind_count; index++) {
        if (!row_valid(config, index)) return false;
    }
    return true;
}

static bool past_parts(const ports_kfs_dirent_t *entry) {
    size_t compared = entry->name_len < BLOBS_PART_PREFIX_BYTES ? entry->name_len : BLOBS_PART_PREFIX_BYTES;
    return memcmp(entry->name, "part-", compared) > 0;
}

static sweep_rc sweep_page(blobs *store, uint32_t count) {
    ports_kfs_t files = store->config.files;
    for (uint32_t index = 0; index < count; index++) {
        const ports_kfs_dirent_t *entry = &store->listing[index];
        core_str_t name = {.ptr = entry->name, .len = entry->name_len};
        ports_kfs_err_t removed;
        if (entry->name_len > PORTS_KFS_NAME_MAX || past_parts(entry)) return SWEEP_DONE;
        if (!blobs_is_part_name(entry->name, entry->name_len)) continue;
        removed = files.ops->remove(files.ctx, name);
        if (removed != PORTS_KFS_OK && removed != PORTS_KFS_E_NOT_FOUND) return SWEEP_FAILED;
    }
    return SWEEP_MORE;
}

bool blobs_sweep(blobs *store) {
    ports_kfs_t files = store->config.files;
    blobs_name after;
    core_str_t from = {.ptr = after.text, .len = sizeof SWEEP_FROM - 1u};
    bool more = true;
    memcpy(after.text, SWEEP_FROM, sizeof SWEEP_FROM);
    while (more) {
        uint32_t count = 0;
        sweep_rc page;
        if (files.ops->list(files.ctx, from, store->listing, BLOBS_LISTING, &count, &more) != PORTS_KFS_OK) return false;
        if (count == 0 || count > BLOBS_LISTING) return count == 0 && !more;
        page = sweep_page(store, count);
        if (page != SWEEP_MORE) return page == SWEEP_DONE;
        from.len = store->listing[count - 1u].name_len;
        memcpy(after.text, store->listing[count - 1u].name, from.len);
    }
    return true;
}

bool blobs_init(blobs *store, const blobs_config *config) {
    if (store == NULL) return false;
    memset(store, 0, offsetof(blobs, listing));
    if (!config_valid(config)) return false;
    store->config = *config;
    memcpy(store->kinds, config->kinds, config->kind_count * sizeof(blobs_kinds));
    store->config.kinds = store->kinds;
    store->inlet = (drv_inlet){.host = config->host, .bytes = store->held, .capacity = (uint32_t)sizeof store->held};
    if (!blobs_sweep(store)) return false;
    store->config.windows->next = 0;
    store->ready = true;
    return true;
}

bool blobs_room(blobs *store, uint32_t len) {
    ports_kfs_t files = store->config.files;
    uint64_t free_bytes = 0;
    if (files.ops->free_bytes(files.ctx, &free_bytes) != PORTS_KFS_OK) return false;
    if (free_bytes < store->config.keep_free_bytes) return false;
    return free_bytes - store->config.keep_free_bytes >= len;
}

static bool same_bytes(blobs *store, core_str_t name, const unsigned char *bytes, uint32_t len) {
    ports_kfs_t files = store->config.files;
    uint32_t offset = 0;
    while (offset < len) {
        size_t got = 0;
        uint32_t want = len - offset < BLOBS_CHUNK_BYTES ? len - offset : BLOBS_CHUNK_BYTES;
        if (files.ops->read_at(files.ctx, name, offset, store->chunk, want, &got) != PORTS_KFS_OK) return false;
        if (got != want || memcmp(store->chunk, bytes + offset, want) != 0) return false;
        offset += want;
    }
    return true;
}

static bool already_kept(blobs *store, core_str_t name, const unsigned char *bytes, uint32_t len) {
    ports_kfs_t files = store->config.files;
    size_t size = 0;
    ports_kfs_err_t probe = files.ops->read_all(files.ctx, name, NULL, 0, &size);
    if (probe != PORTS_KFS_OK && probe != PORTS_KFS_E_TOO_BIG) return false;
    return size == len && same_bytes(store, name, bytes, len);
}

bool blobs_keep(blobs *store, const unsigned char *bytes, uint32_t len, const unsigned char *hash) {
    blobs_name name;
    core_str_t final_name = blobs_final_name(&name, hash);
    ports_kfs_t files = store->config.files;
    if (already_kept(store, final_name, bytes, len)) return true;
    if (!blobs_room(store, len)) return false;
    return files.ops->replace(files.ctx, final_name, bytes, len, BLOBS_FILE_MODE) == PORTS_KFS_OK;
}
