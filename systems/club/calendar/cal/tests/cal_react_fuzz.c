#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/calendar/cal/cal.h"

enum { PREPARED_EVENTS = 6, PREPARED_SERIES = 4, LOG_CAP = 512 };

static cal_slice_t g_live, g_replayed;
static ev_t g_log[LOG_CAP];
static ev_t g_out[CAL_GAP_REMOVES_MAX];
static size_t g_n_log, g_n_prepared;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static const ev_type_t *row_of(uint16_t id) {
    size_t i;
    for (i = 0; i < cal_n_types; i++) {
        if (cal_types[i].id == id) return &cal_types[i];
    }
    return NULL;
}

static void log_and_fold(const ev_t *e) {
    require(g_n_log < LOG_CAP);
    g_log[g_n_log++] = *e;
    cal_fold(&g_live, e);
}

static void prepare_fact(uint16_t type, const void *payload, size_t n) {
    ev_t e;
    require(ev_put(&e, row_of(type), payload, n));
    log_and_fold(&e);
}

static void prepare_event(uint8_t n) {
    cal_event_core_t c;
    cal_event_series_t s;
    memset(&c, 0, sizeof c);
    c.id[0] = (uint8_t)(n * 40u);
    c.start_utc = 1000 * (int64_t)n;
    c.end_utc = c.start_utc + 500;
    c.brand = 1;
    c.status = 1;
    prepare_fact(CAL_EVENT_SET, &c, sizeof c);
    memcpy(s.id, c.id, sizeof s.id);
    memset(s.series, 0, sizeof s.series);
    s.series[0] = (uint8_t)(1u + n % PREPARED_SERIES);
    prepare_fact(CAL_EVENT_SERIES_SET, &s, sizeof s);
}

static void prepare(void) {
    cal_brand_t b;
    cal_series_t s;
    uint8_t i;
    memset(&g_live, 0, sizeof g_live);
    g_n_log = 0;
    memset(&b, 0, sizeof b);
    b.brand = 1;
    prepare_fact(CAL_BRAND_SET, &b, sizeof b);
    for (i = 0; i < PREPARED_SERIES; i++) {
        memset(&s, 0, sizeof s);
        s.id[0] = (uint8_t)(1u + i);
        s.name[0] = (char)('A' + i);
        prepare_fact(CAL_SERIES_SET, &s, sizeof s);
    }
    for (i = 0; i < PREPARED_EVENTS; i++) prepare_event(i);
    g_n_prepared = g_n_log;
}

static void require_counts_match(const cal_slice_t *s) {
    uint32_t events = 0, series = 0, i;
    static const uint8_t zero[16] = {0};
    for (i = 0; i < CAL_EVENTS_CAP; i++) events += s->ev[i].used ? 1u : 0u;
    for (i = 0; i < CAL_SERIES_CAP; i++) series += memcmp(s->series[i].id, zero, 16) != 0 ? 1u : 0u;
    require(s->n_events == events && events <= CAL_EVENTS_CAP);
    require(s->n_series == series && series <= CAL_SERIES_CAP);
}

static void react_as(const ev_type_t *row, const uint8_t *data, size_t size) {
    uint8_t payload[EV_PAYLOAD_BYTES];
    ev_t cmd;
    const void *slices[1] = {&g_live};
    rx_emit_t emit = {g_out, 0, CAL_GAP_REMOVES_MAX};
    size_t i;
    memset(payload, 0, sizeof payload);
    memcpy(payload, data, size < row->payload ? size : row->payload);
    require(ev_put(&cmd, row, payload, row->payload));
    cmd.h.corr = 7;
    cal_import_react(slices, &cmd, &emit);
    require(emit.n <= CAL_GAP_REMOVES_MAX);
    require(row->cls == EV_EPHEMERAL || emit.n == 0);
    for (i = 0; i < emit.n; i++) {
        const ev_type_t *fact = row_of(g_out[i].h.type);
        require(g_out[i].h.corr == 7 && fact != NULL && fact->cls == EV_DURABLE);
        log_and_fold(&g_out[i]);
    }
    require_counts_match(&g_live);
}

static void require_replay_equal(void) {
    size_t i;
    memset(&g_replayed, 0, sizeof g_replayed);
    for (i = 0; i < g_n_log; i++) cal_fold(&g_replayed, &g_log[i]);
    require(memcmp(&g_replayed, &g_live, sizeof g_live) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t i;
    if (g_n_prepared == 0) prepare();
    g_n_log = 0;
    memset(&g_live, 0, sizeof g_live);
    for (i = 0; i < g_n_prepared; i++) cal_fold(&g_live, &g_log[i]);
    g_n_log = g_n_prepared;
    for (i = 0; i < cal_n_types; i++) {
        size_t skip = size == 0 ? 0 : i % size;
        react_as(&cal_types[i], data + skip, size - skip);
    }
    require_replay_equal();
    return 0;
}
