#include <string.h>

#include "systems/club/root/app/app.h"
#include "systems/club/root/app/src/internal.h"

enum { ROOT_TYPE_IDS = 0x100 };

static uint16_t type_at(const unsigned char *record) {
    ev_hdr_t h;
    memcpy(&h, record, sizeof h);
    return h.type;
}

static bool is_command(const app_t *a, uint16_t type) {
    const ev_type_t *row = hub_type(&a->hub_, type);
    bool root = type >= CLUB_BASE_ROOT && type < CLUB_BASE_ROOT + ROOT_TYPE_IDS;
    return row != NULL && row->cls == EV_EPHEMERAL && !root;
}

static app_rc_t check_records(const app_t *a, const unsigned char *records, size_t len) {
    if (len % sizeof(ev_t) != 0) {
        return APP_E_FORMAT;
    }
    for (size_t off = 0; off < len; off += sizeof(ev_t)) {
        if (!is_command(a, type_at(records + off))) {
            return APP_E_FORMAT;
        }
    }
    return APP_OK;
}

static app_rc_t import_one(app_t *a, const ev_t *command, app_import_t *counts) {
    hub_out_t out = app_plain_out(a);
    hub_rc_t rc;
    a->import_ = counts;
    rc = hub_run(&a->hub_, command, &out, NULL);
    a->import_ = NULL;
    app_count_run(a, rc);
    if (a->dead_) {
        return APP_E_LOG;
    }
    if (rc != HUB_OK) {
        return APP_E_RUNTIME;
    }
    counts->commands++;
    return APP_OK;
}

static app_rc_t import_records(app_t *a, const unsigned char *records, size_t len, app_import_t *counts) {
    app_rc_t rc = check_records(a, records, len);
    for (size_t off = 0; rc == APP_OK && off < len; off += sizeof(ev_t)) {
        ev_t e;
        memcpy(&e, records + off, sizeof e);
        rc = import_one(a, &e, counts);
    }
    return rc;
}

static app_rc_t usable(const app_t *a, app_import_t *counts) {
    if (a == NULL || counts == NULL || !a->open_) {
        return APP_E_ARG;
    }
    return a->dead_ ? APP_E_LOG : APP_OK;
}

app_rc_t app_import(app_t *a, const void *records, size_t len, app_import_t *counts) {
    if (counts != NULL) {
        *counts = (app_import_t){0, 0, 0};
    }
    app_rc_t rc = usable(a, counts);
    if (rc == APP_OK && records == NULL && len > 0) {
        rc = APP_E_ARG;
    }
    return rc == APP_OK ? import_records(a, records, len, counts) : rc;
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
            rc = apply ? import_records(a, a->io_, want, counts) : check_records(a, a->io_, want);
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
    rc = usable(a, counts);
    if (rc != APP_OK) {
        return rc;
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
