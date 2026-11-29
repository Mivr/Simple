/* trace: canonical JSON-lines records and a rolling FNV-1a hash. See lib/sim/trace/trace.h. */
#include "lib/sim/trace/trace.h"

#include "lib/base/core/buf.h"
#include "lib/fmt/jw/jw.h"

#define FNV_BASIS 0xcbf29ce484222325ull
#define FNV_PRIME 0x100000001b3ull

enum { ST_NOT_READY = 0, ST_READY = 1 };

static uint64_t fnv_bytes(uint64_t h, const char *p, size_t n) {
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= (unsigned char)p[i];
        h *= FNV_PRIME;
    }
    return h;
}

static bool str_valid(core_str_t s) {
    return s.len == 0 || s.ptr != NULL;
}

static bool ready(const trace_t *t) {
    return t != NULL && t->state_ == ST_READY;
}

bool trace_init(trace_t *t, trace_sink_t sink, void *line_buf, size_t cap) {
    if (t == NULL) return false;
    t->sink_ = sink;
    t->buf_ = (char *)line_buf;
    t->cap_ = cap;
    t->hash_ = 0;
    t->lines_ = 0;
    t->state_ = ST_NOT_READY;
    if (sink.write == NULL || line_buf == NULL || cap == 0) return false;
    t->hash_ = FNV_BASIS;
    t->state_ = ST_READY;
    return true;
}

/* Hands the finished line to the sink once; a sink failure is sticky. */
static bool commit(trace_t *t, const core_buf_t *b, const json_writer_t *w) {
    if (!json_w_ok(w)) return false;
    if (!t->sink_.write(t->sink_.ctx, t->buf_, core_buf_len(b))) {
        t->state_ = ST_NOT_READY; /* sticky; the hash and line count stay frozen */
        return false;
    }
    t->hash_ = fnv_bytes(t->hash_, t->buf_, core_buf_len(b));
    t->lines_++;
    return true;
}

static void key_u64(json_writer_t *w, const char *key, uint64_t v) {
    json_w_key(w, core_str_from_cstr(key));
    json_w_u64(w, v);
}

static void key_str(json_writer_t *w, const char *key, core_str_t v) {
    json_w_key(w, core_str_from_cstr(key));
    json_w_string(w, v);
}

/* Opens the object and writes "k" and "ms". */
static void head(json_writer_t *w, const char *kind, uint64_t ms) {
    json_w_begin_object(w);
    key_str(w, "k", core_str_from_cstr(kind));
    key_u64(w, "ms", ms);
}

/* Cannot fail: init guarantees a non-NULL buffer with cap >= 1, and b and w are non-NULL. */
static void begin_line(const trace_t *t, core_buf_t *b, json_writer_t *w) {
    (void)core_buf_init(b, t->buf_, t->cap_);
    (void)json_w_init(w, b);
}

static bool finish_json_line(trace_t *t, core_buf_t *b, json_writer_t *w) {
    json_w_end_object(w);
    core_buf_put_char(b, '\n');
    return commit(t, b, w);
}

bool trace_effect(trace_t *t, uint64_t mono_ms, core_str_t kind, core_str_t detail) {
    core_buf_t b;
    json_writer_t w;
    if (!ready(t) || !str_valid(kind) || !str_valid(detail)) return false;
    begin_line(t, &b, &w);
    head(&w, "fx", mono_ms);
    key_str(&w, "kind", kind);
    key_str(&w, "detail", detail);
    return finish_json_line(t, &b, &w);
}

static const ev_type_t *find_type(const trace_types_t *types, uint16_t id) {
    size_t i;
    for (i = 0; i < types->n; i++) {
        if (types->tab[i].id == id) return &types->tab[i];
    }
    return NULL;
}

/* Appends the first `n` payload bytes as lower-case hex; n <= EV_PAYLOAD_BYTES. */
static void put_hex(core_buf_t *b, const ev_t *e, size_t n) {
    static const char digits[] = "0123456789abcdef";
    size_t i;
    for (i = 0; i < n; i++) {
        core_buf_put_char(b, digits[e->p.b[i] >> 4]);
        core_buf_put_char(b, digits[e->p.b[i] & 15u]);
    }
}

bool trace_event(trace_t *t, uint64_t mono_ms, const ev_t *e, const trace_types_t *types) {
    core_buf_t b;
    json_writer_t w;
    core_str_t name;
    const ev_type_t *row;
    if (!ready(t) || e == NULL || types == NULL || types->tab == NULL) return false;
    row = find_type(types, e->h.type);
    if (row == NULL || row->ver != e->h.ver || row->payload > EV_PAYLOAD_BYTES || row->name == NULL) return false;
    name = core_str_from_cstr(row->name);
    begin_line(t, &b, &w);
    head(&w, "ev", mono_ms);
    key_u64(&w, "seq", e->h.seq);
    key_str(&w, "type", name);
    key_u64(&w, "ver", e->h.ver);
    key_u64(&w, "flags", e->h.flags);
    key_u64(&w, "corr", e->h.corr);
    core_buf_put(&b, ",\"p\":\"", 6);
    put_hex(&b, e, row->payload);
    core_buf_put(&b, "\"}\n", 3);
    return commit(t, &b, &w);
}

static bool snapshot_ok(core_str_t s) {
    size_t i;
    if (s.len == 0 || s.ptr == NULL) return false;
    for (i = 0; i < s.len; i++) {
        if ((unsigned char)s.ptr[i] < 0x20u) return false;
    }
    return true;
}

bool trace_view(trace_t *t, uint64_t mono_ms, core_str_t snapshot_json) {
    core_buf_t b;
    json_writer_t w;
    if (!ready(t) || !snapshot_ok(snapshot_json)) return false;
    begin_line(t, &b, &w);
    core_buf_put(&b, "{\"k\":\"vw\",\"ms\":", 15);
    core_buf_put_u64(&b, mono_ms);
    core_buf_put(&b, ",\"s\":", 5);
    core_buf_put_str(&b, snapshot_json);
    core_buf_put(&b, "}\n", 2);
    return commit(t, &b, &w);
}

uint64_t trace_hash(const trace_t *t) {
    return t == NULL ? 0 : t->hash_;
}

uint64_t trace_lines(const trace_t *t) {
    return t == NULL ? 0 : t->lines_;
}

bool trace_first_diff(core_str_t a, core_str_t b, uint64_t *line, uint64_t *byte) {
    size_t i;
    uint64_t nl = 0;
    if (!str_valid(a) || !str_valid(b)) return false;
    for (i = 0; i < a.len && i < b.len && a.ptr[i] == b.ptr[i]; i++) {
        if (a.ptr[i] == '\n') nl++;
    }
    if (i == a.len && i == b.len) return false;
    if (line != NULL) *line = nl + 1;
    if (byte != NULL) *byte = i;
    return true;
}
