#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static rawfile_rc commit_checks(const rawfile *file, const unsigned char *group, uint32_t used, uint32_t cap) {
    if (file == NULL) return RAWFILE_ARG;
    if (!file->open || file->read_only) return RAWFILE_CLOSED;
    if (!rawfile_aligned(group) || used > file->group_max) return RAWFILE_ARG;
    if ((uint64_t)used + RAWFILE_COMMIT_BYTES > cap) return RAWFILE_ARG;
    return RAWFILE_OK;
}

static bool count_sealed(const rawfile *file, const unsigned char *group, uint32_t used, uint32_t *records) {
    rawfile_record record;
    uint32_t position = 0;
    while (position < used) {
        if (!rawfile_parse(group + position, used - position, file->synced_end + position, &record)) return false;
        if (record.type == RAWFILE_COMMIT) return false;
        *records += 1;
        position += record.size;
    }
    return true;
}

static rawfile_rc commit_failed(rawfile *file, ports_kfs_err_t cause) {
    ports_kfs_err_t cut = file->files.ops->truncate(file->files.ctx, file->name, file->synced_end);
    file->open = false;
    if (cut != PORTS_KFS_OK) {
        file->guard->poisoned = true;
        rawfile_mark_write(file->files, file->name, file->synced_end);
    }
    return cause == PORTS_KFS_E_NO_SPACE ? RAWFILE_NO_SPACE : RAWFILE_IO;
}

static rawfile_rc commit_write(rawfile *file, unsigned char *group, uint32_t used, uint32_t records) {
    rawfile_commit_fields fields = {used, records, file->next_group, file->value};
    ports_kfs_err_t err = file->files.ops->append_sync(file->files.ctx, file->name, group, used);
    if (err == PORTS_KFS_OK) {
        rawfile_put_commit(group + used, &fields);
        err = file->files.ops->append_sync(file->files.ctx, file->name, group + used, RAWFILE_COMMIT_BYTES);
    }
    if (err != PORTS_KFS_OK) return commit_failed(file, err);
    file->synced_end += (uint64_t)used + RAWFILE_COMMIT_BYTES;
    file->next_group++;
    return RAWFILE_OK;
}

rawfile_rc rawfile_commit(rawfile *file, unsigned char *group, uint32_t used, uint32_t cap) {
    uint32_t records = 0;
    rawfile_rc result = commit_checks(file, group, used, cap);
    if (result != RAWFILE_OK || used == 0) return result;
    if (!count_sealed(file, group, used, &records)) {
        file->open = false;
        return RAWFILE_DAMAGED;
    }
    return commit_write(file, group, used, records);
}
