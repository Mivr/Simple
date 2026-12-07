#include "lib/rt/dlog/dlog.h"

#include <string.h>

_Static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__, "records are ev_t bytes as stored on a little-endian host");

enum {
    HDR_VERSION = 1,
    HDR_AT_VERSION = 8,
    HDR_AT_REC_BYTES = 12,
    HDR_AT_FIRST_SEQ = 16,
    HDR_AT_RESERVED = 24,
    HDR_AT_CRC = 28,
    REC_AT_CRC = 96,
    REC_AT_SEQ_LO = 100,
    EV_AT_SEQ = 8,
    CHUNK_MAX_RECORDS = 4096,
    NEW_FILE_MODE = 0600
};

static const uint32_t CRC32C_REFLECTED_POLY = 0x82F63B78u;
static const uint64_t SEQ_EXHAUSTED = UINT64_MAX;

typedef struct scan_t {
    ports_kfs_t fs;
    core_str_t name;
    unsigned char *io;
    size_t chunk;
    dlog_visit_fn fn;
    void *ctx;
    uint64_t next;
    uint64_t end;
    uint64_t count;
    uint64_t torn;
    bool at_eof;
} scan_t;

static uint32_t crc32c(const unsigned char *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= (uint32_t)p[i];
        for (unsigned k = 0; k < 8u; k++) {
            c = (c >> 1) ^ (CRC32C_REFLECTED_POLY & (0u - (c & 1u)));
        }
    }
    return c ^ 0xFFFFFFFFu;
}

static void put_le32(unsigned char *p, uint32_t v) {
    for (unsigned i = 0; i < 4u; i++) {
        p[i] = (unsigned char)(v >> (8u * i));
    }
}

static void put_le64(unsigned char *p, uint64_t v) {
    put_le32(p, (uint32_t)v);
    put_le32(p + 4, (uint32_t)(v >> 32));
}

static uint32_t get_le32(const unsigned char *p) {
    uint32_t v = 0;
    for (unsigned i = 0; i < 4u; i++) {
        v |= (uint32_t)p[i] << (8u * i);
    }
    return v;
}

static uint64_t get_le64(const unsigned char *p) {
    return (uint64_t)get_le32(p) | ((uint64_t)get_le32(p + 4) << 32);
}

static bool seq_storable(uint64_t seq) {
    return seq != 0 && seq != SEQ_EXHAUSTED;
}

static void header_build(unsigned char *h, uint64_t first_seq) {
    memset(h, 0, DLOG_HDR_BYTES);
    put_le64(h, DLOG_MAGIC);
    put_le32(h + HDR_AT_VERSION, HDR_VERSION);
    put_le32(h + HDR_AT_REC_BYTES, DLOG_REC_BYTES);
    put_le64(h + HDR_AT_FIRST_SEQ, first_seq);
    put_le32(h + HDR_AT_CRC, crc32c(h, HDR_AT_CRC));
}

static bool header_parse(const unsigned char *h, uint64_t *first_seq) {
    *first_seq = get_le64(h + HDR_AT_FIRST_SEQ);
    return get_le64(h) == DLOG_MAGIC && get_le32(h + HDR_AT_VERSION) == HDR_VERSION &&
           get_le32(h + HDR_AT_REC_BYTES) == DLOG_REC_BYTES && get_le32(h + HDR_AT_RESERVED) == 0 &&
           get_le32(h + HDR_AT_CRC) == crc32c(h, HDR_AT_CRC) && seq_storable(*first_seq);
}

static void record_build(unsigned char *r, const ev_t *e) {
    memcpy(r, e, sizeof(ev_t));
    put_le32(r + REC_AT_CRC, crc32c(r, sizeof(ev_t)));
    put_le32(r + REC_AT_SEQ_LO, (uint32_t)e->h.seq);
}

static uint64_t record_seq(const unsigned char *r) {
    return get_le64(r + EV_AT_SEQ);
}

static bool record_trailer_matches(const unsigned char *r) {
    return get_le32(r + REC_AT_CRC) == crc32c(r, sizeof(ev_t)) &&
           get_le32(r + REC_AT_SEQ_LO) == (uint32_t)record_seq(r);
}

static dlog_rc_t rc_of_port(ports_kfs_err_t e) {
    if (e == PORTS_KFS_OK) {
        return DLOG_OK;
    }
    return e == PORTS_KFS_E_NAME ? DLOG_ARG : DLOG_IO;
}

static bool port_usable(ports_kfs_t fs) {
    return fs.ops != NULL && fs.ops->read_at != NULL && fs.ops->truncate != NULL && fs.ops->replace != NULL &&
           fs.ops->append_sync != NULL;
}

static ports_kfs_err_t read_window(const scan_t *s, uint64_t off, size_t cap, size_t *n) {
    ports_kfs_err_t e = s->fs.ops->read_at(s->fs.ctx, s->name, off, s->io, cap, n);
    if (e == PORTS_KFS_OK && *n > cap) {
        return PORTS_KFS_E_IO;
    }
    return e;
}

static dlog_rc_t create_log(scan_t *s, uint64_t first_seq) {
    unsigned char h[DLOG_HDR_BYTES];
    header_build(h, first_seq);
    dlog_rc_t rc = rc_of_port(s->fs.ops->replace(s->fs.ctx, s->name, h, sizeof h, NEW_FILE_MODE));
    s->next = first_seq;
    s->end = DLOG_HDR_BYTES;
    s->at_eof = true;
    return rc;
}

static dlog_rc_t open_header(scan_t *s, uint64_t first_seq) {
    size_t n = 0;
    ports_kfs_err_t e = read_window(s, 0, DLOG_HDR_BYTES, &n);
    if (e == PORTS_KFS_E_NOT_FOUND) {
        return create_log(s, first_seq);
    }
    if (e != PORTS_KFS_OK) {
        return rc_of_port(e);
    }
    if (n < DLOG_HDR_BYTES || !header_parse(s->io, &s->next)) {
        return DLOG_CORRUPT;
    }
    s->end = DLOG_HDR_BYTES;
    return DLOG_OK;
}

static dlog_rc_t nothing_after(scan_t *s, uint64_t off) {
    size_t n = 0;
    dlog_rc_t rc = rc_of_port(read_window(s, off, 1, &n));
    if (rc != DLOG_OK) {
        return rc;
    }
    return n == 0 ? DLOG_OK : DLOG_CORRUPT;
}

static dlog_rc_t bad_trailer(scan_t *s, size_t left, size_t n) {
    if (left > DLOG_REC_BYTES) {
        return DLOG_CORRUPT;
    }
    dlog_rc_t rc = n < s->chunk ? DLOG_OK : nothing_after(s, s->end + DLOG_REC_BYTES);
    s->torn = DLOG_REC_BYTES;
    s->at_eof = true;
    return rc;
}

static dlog_rc_t visit(scan_t *s, const unsigned char *r) {
    if (record_seq(r) != s->next || !seq_storable(s->next)) {
        return DLOG_CORRUPT;
    }
    ev_t e;
    memcpy(&e, r, sizeof e);
    if (s->fn != NULL && !s->fn(s->ctx, &e)) {
        return DLOG_ARG;
    }
    s->next++;
    s->end += DLOG_REC_BYTES;
    s->count++;
    return DLOG_OK;
}

static dlog_rc_t scan_chunk(scan_t *s, size_t n) {
    size_t at = 0;
    while (n - at >= DLOG_REC_BYTES) {
        const unsigned char *r = s->io + at;
        if (!record_trailer_matches(r)) {
            return bad_trailer(s, n - at, n);
        }
        dlog_rc_t rc = visit(s, r);
        if (rc != DLOG_OK) {
            return rc;
        }
        at += DLOG_REC_BYTES;
    }
    if (n < s->chunk) {
        s->torn = n - at;
        s->at_eof = true;
    }
    return DLOG_OK;
}

static dlog_rc_t scan_records(scan_t *s) {
    dlog_rc_t rc = DLOG_OK;
    while (rc == DLOG_OK && !s->at_eof) {
        size_t n = 0;
        rc = rc_of_port(read_window(s, s->end, s->chunk, &n));
        if (rc == DLOG_OK) {
            rc = scan_chunk(s, n);
        }
    }
    return rc;
}

static dlog_rc_t cut_torn_tail(const scan_t *s, uint64_t *torn_bytes) {
    if (s->torn == 0) {
        return DLOG_OK;
    }
    dlog_rc_t rc = rc_of_port(s->fs.ops->truncate(s->fs.ctx, s->name, s->end));
    if (rc == DLOG_OK) {
        *torn_bytes = s->torn;
    }
    return rc;
}

static size_t chunk_for(size_t io_cap) {
    size_t records = io_cap / DLOG_REC_BYTES;
    return (records < CHUNK_MAX_RECORDS ? records : CHUNK_MAX_RECORDS) * DLOG_REC_BYTES;
}

static void reset_outputs(dlog_t *l, uint64_t *n_events, uint64_t *torn_bytes) {
    if (l != NULL) {
        *l = (dlog_t){0};
    }
    if (n_events != NULL) {
        *n_events = 0;
    }
    if (torn_bytes != NULL) {
        *torn_bytes = 0;
    }
}

static bool open_args_valid(const dlog_t *l, ports_kfs_t fs, uint64_t first_seq, const void *io, size_t io_cap,
                            const uint64_t *n_events, const uint64_t *torn_bytes) {
    return l != NULL && io != NULL && io_cap >= DLOG_REC_BYTES && seq_storable(first_seq) && n_events != NULL &&
           torn_bytes != NULL && port_usable(fs);
}

static dlog_rc_t open_scan(scan_t *s, uint64_t first_seq, uint64_t *torn_bytes) {
    dlog_rc_t rc = open_header(s, first_seq);
    if (rc == DLOG_OK) {
        rc = scan_records(s);
    }
    if (rc == DLOG_OK) {
        rc = cut_torn_tail(s, torn_bytes);
    }
    return rc;
}

dlog_rc_t dlog_open(dlog_t *l, ports_kfs_t fs, core_str_t name, uint64_t first_seq, void *io, size_t io_cap,
                    dlog_visit_fn fn, void *ctx, uint64_t *n_events, uint64_t *torn_bytes) {
    reset_outputs(l, n_events, torn_bytes);
    if (!open_args_valid(l, fs, first_seq, io, io_cap, n_events, torn_bytes)) {
        return DLOG_ARG;
    }
    scan_t s = {.fs = fs, .name = name, .io = io, .chunk = chunk_for(io_cap), .fn = fn, .ctx = ctx};
    dlog_rc_t rc = open_scan(&s, first_seq, torn_bytes);
    *n_events = s.count;
    if (rc == DLOG_OK) {
        *l = (dlog_t){.fs_ = fs, .name_ = name, .next_seq_ = s.next, .bytes_ = s.end, .open_ = true};
    }
    return rc;
}

static void undo_failed_append(dlog_t *l) {
    if (l->fs_.ops->truncate(l->fs_.ctx, l->name_, l->bytes_) != PORTS_KFS_OK) {
        *l = (dlog_t){0};
    }
}

static dlog_rc_t write_records(dlog_t *l, const unsigned char *p, size_t count) {
    if (l->fs_.ops->append_sync(l->fs_.ctx, l->name_, p, count * DLOG_REC_BYTES) != PORTS_KFS_OK) {
        undo_failed_append(l);
        return DLOG_IO;
    }
    l->next_seq_ += count;
    l->bytes_ += (uint64_t)count * DLOG_REC_BYTES;
    return DLOG_OK;
}

dlog_rc_t dlog_append(dlog_t *l, const ev_t *e) {
    if (l == NULL || !l->open_ || e == NULL) {
        return DLOG_ARG;
    }
    if (e->h.seq != l->next_seq_ || !seq_storable(l->next_seq_)) {
        return DLOG_SEQ;
    }
    unsigned char r[DLOG_REC_BYTES];
    record_build(r, e);
    return write_records(l, r, 1);
}

static bool batch_args_valid(const dlog_t *l, const ev_t *events, size_t n, const void *io, size_t io_cap) {
    if (l == NULL || !l->open_) {
        return false;
    }
    return n == 0 || (events != NULL && io != NULL && io_cap / DLOG_REC_BYTES >= n);
}

static bool batch_seqs_follow(const dlog_t *l, const ev_t *events, size_t n) {
    uint64_t want = l->next_seq_;
    for (size_t i = 0; i < n; i++) {
        if (events[i].h.seq != want || !seq_storable(want)) {
            return false;
        }
        want++;
    }
    return true;
}

dlog_rc_t dlog_append_batch(dlog_t *l, const ev_t *events, size_t n, void *io, size_t io_cap) {
    if (!batch_args_valid(l, events, n, io, io_cap)) {
        return DLOG_ARG;
    }
    if (n == 0) {
        return DLOG_OK;
    }
    if (!batch_seqs_follow(l, events, n)) {
        return DLOG_SEQ;
    }
    unsigned char *r = io;
    for (size_t i = 0; i < n; i++) {
        record_build(r + i * DLOG_REC_BYTES, &events[i]);
    }
    return write_records(l, r, n);
}

uint64_t dlog_next_seq(const dlog_t *l) {
    return l != NULL && l->open_ ? l->next_seq_ : 0;
}

uint64_t dlog_bytes(const dlog_t *l) {
    return l != NULL && l->open_ ? l->bytes_ : 0;
}
