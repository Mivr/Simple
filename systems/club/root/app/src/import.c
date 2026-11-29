#include <string.h>

#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/internal.h"

static uint16_t type_at(const unsigned char *record) {
    ev_hdr_t h;
    memcpy(&h, record, sizeof h);
    return h.type;
}

static bool is_command(uint16_t type) {
    return type >= CAL_PUT_EVENT && type <= CAL_DROP_EVENT;
}

static app_rc_t check_records(const unsigned char *records, size_t len) {
    if (len % sizeof(ev_t) != 0) {
        return APP_E_FORMAT;
    }
    for (size_t off = 0; off < len; off += sizeof(ev_t)) {
        if (!is_command(type_at(records + off))) {
            return APP_E_FORMAT;
        }
    }
    return APP_OK;
}

static app_rc_t append_fact(app_t *a, const ev_t *fact, app_import_t *counts) {
    ev_t e = *fact;
    e.h.seq = dlog_next_seq(&a->dlog_);
    if (e.h.seq == 0 || dlog_append(&a->dlog_, &e) != DLOG_OK) {
        return APP_E_LOG;
    }
    counts->facts++;
    if (e.h.type == CAL_REJECTED) {
        counts->rejected++;
    }
    return APP_OK;
}

static app_rc_t import_one(app_t *a, const ev_t *command, app_import_t *counts) {
    app_rc_t rc = APP_OK;
    memcpy(&a->undo_, &a->cal_, sizeof a->cal_);
    if (!app_step(a, command) || a->fx_.n > 1) {
        rc = APP_E_RUNTIME;
    } else if (a->fx_.n == 1) {
        rc = append_fact(a, &a->fx_.ev[0], counts);
    }
    if (rc != APP_OK) {
        memcpy(&a->cal_, &a->undo_, sizeof a->cal_);
        return rc;
    }
    counts->commands++;
    return APP_OK;
}

static app_rc_t import_records(app_t *a, const unsigned char *records, size_t len, app_import_t *counts) {
    app_rc_t rc = check_records(records, len);
    for (size_t off = 0; rc == APP_OK && off < len; off += sizeof(ev_t)) {
        ev_t e;
        memcpy(&e, records + off, sizeof e);
        rc = import_one(a, &e, counts);
    }
    return rc;
}

app_rc_t app_import(app_t *a, const void *records, size_t len, app_import_t *counts) {
    if (counts != NULL) {
        *counts = (app_import_t){0, 0, 0};
    }
    if (a == NULL || counts == NULL || !a->open_ || (records == NULL && len > 0)) {
        return APP_E_ARG;
    }
    return import_records(a, records, len, counts);
}

static app_rc_t kfs_rc(ports_kfs_err_t e) {
    if (e == PORTS_KFS_E_NOT_FOUND) {
        return APP_E_NOT_FOUND;
    }
    return e == PORTS_KFS_E_NAME ? APP_E_NAME : APP_E_IO;
}

static app_rc_t file_size(app_t *a, core_str_t name, uint64_t *size) {
    size_t n = 0;
    ports_kfs_err_t e = a->fs_.ops->read_all(a->fs_.ctx, name, NULL, 0, &n);
    if (e != PORTS_KFS_OK && e != PORTS_KFS_E_TOO_BIG) {
        return kfs_rc(e);
    }
    *size = n;
    return *size % sizeof(ev_t) == 0 ? APP_OK : APP_E_FORMAT;
}

static app_rc_t read_chunk(app_t *a, core_str_t name, uint64_t off, size_t want) {
    size_t n = 0;
    ports_kfs_err_t e = a->fs_.ops->read_at(a->fs_.ctx, name, off, a->io_, want, &n);
    if (e != PORTS_KFS_OK) {
        return kfs_rc(e);
    }
    return n == want ? APP_OK : APP_E_IO;
}

static app_rc_t scan_file(app_t *a, core_str_t name, uint64_t size, bool apply, app_import_t *counts) {
    app_rc_t rc = APP_OK;
    for (uint64_t off = 0; rc == APP_OK && off < size; off += sizeof a->io_) {
        size_t want = size - off < sizeof a->io_ ? (size_t)(size - off) : sizeof a->io_;
        rc = read_chunk(a, name, off, want);
        if (rc == APP_OK) {
            rc = apply ? import_records(a, a->io_, want, counts) : check_records(a->io_, want);
        }
    }
    return rc;
}

app_rc_t app_import_file(app_t *a, core_str_t name, app_import_t *counts) {
    uint64_t size = 0;
    app_rc_t rc;
    if (counts != NULL) {
        *counts = (app_import_t){0, 0, 0};
    }
    if (a == NULL || counts == NULL || !a->open_) {
        return APP_E_ARG;
    }
    if (core_str_eq(name, app_log_name())) {
        return APP_E_NAME;
    }
    rc = file_size(a, name, &size);
    if (rc == APP_OK) {
        rc = scan_file(a, name, size, false, counts);
    }
    return rc == APP_OK ? scan_file(a, name, size, true, counts) : rc;
}
