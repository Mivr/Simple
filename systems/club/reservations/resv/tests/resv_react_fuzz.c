#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/reservations/resv/tests/rvfx.h"

enum { LOG_CAP = 4096, STEPS = 64, ROWS = 6 };

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t at;
} input_t;

static rvfx_store_t g_st, g_again;
static ev_t g_log[LOG_CAP];
static size_t g_n_log;
static const char *const g_tables[] = {"booth-1", "booth-2", "terrace-3", ""};
static const char *const g_texts[] = {"Mira Example", "+000 000 0101", "kim@example.com", "", "Window seat"};

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) abort();
}

static uint8_t next(input_t *in) {
    return in->at < in->size ? in->data[in->at++] : 0;
}

static void copy_table(char table[RESV_TABLE_BYTES], uint8_t pick) {
    const char *name = g_tables[pick % 4];
    memset(table, 0, RESV_TABLE_BYTES);
    memcpy(table, name, strlen(name));
}

static void put_row(input_t *in) {
    uint8_t pick = next(in);
    resv_core_t c = rvfx_core(1u + pick % ROWS, 1u + (pick >> 7), "booth-1", next(in), (uint16_t)(next(in) * 8u));
    copy_table(c.table, next(in));
    c.texts = next(in) & RESV_T_ALL;
    c.status = (next(in) & 1u) ? RESV_CANCELLED : RESV_ACTIVE;
    c.updated_utc += next(in);
    (void)rvfx_put(&g_st, &c);
}

static void owner_of(input_t *in, uint8_t owner[16], bool change) {
    uint8_t pick = next(in);
    if (change) {
        club_id_from_u32(owner, pick % (g_st.core.last_change + 2u));
    } else {
        rvfx_id(owner, 1u + pick % ROWS);
    }
}

static void put_part(input_t *in, uint16_t type) {
    uint8_t owner[16], field = (uint8_t)(next(in) % 6u);
    const char *text = g_texts[next(in) % 5];
    textparts_part_t p;
    owner_of(in, owner, type == RESV_REQUEST_TEXT);
    if (text[0] == '\0') text = rvfx_fill(1u + next(in) * 5u, (char)('a' + next(in) % 26u));
    p = rvfx_part(owner, field, text, next(in) % 4u);
    if ((next(in) & 15u) == 0) p.len = next(in);
    (void)rvfx_send(&g_st, type, &p, sizeof p);
}

static resv_request_t some_request(input_t *in) {
    uint8_t kind = next(in) % 5u, resv = (uint8_t)(1u + next(in) % (ROWS + 1u)), table = next(in);
    resv_request_t r;
    if (kind == RESV_BOOK) {
        uint8_t party = next(in) % 8u;
        return rvfx_book(1u + (table >> 7), g_tables[table % 4], party, 1290, next(in) & 31u);
    }
    if (kind == RESV_CANCEL) return rvfx_cancel(resv);
    if (kind == RESV_REINSTATE) return rvfx_reinstate(resv);
    r = rvfx_update(resv, next(in) & RESV_F_UPDATABLE, g_tables[table % 4], next(in) % 8u, (uint16_t)(next(in) * 6u));
    if ((r.fields & RESV_F_NOTES) != 0 && (next(in) & 1u) != 0) r.texts = RESV_T_NOTES;
    if (kind == 0) r.kind = next(in);
    return r;
}

static void request(input_t *in) {
    resv_request_t r = some_request(in);
    (void)rvfx_send(&g_st, RESV_REQUEST, &r, sizeof r);
}

static void outcome(input_t *in, uint16_t type) {
    uint32_t change = next(in) % (g_st.core.last_change + 2u);
    resv_outcome_t o = rvfx_outcome(change, type == RESV_FAIL ? "website: busy" : NULL);
    if ((next(in) & 15u) == 0) o.kind = 1;
    (void)rvfx_send(&g_st, type, &o, sizeof o);
}

static void small_command(input_t *in, uint8_t op) {
    resv_id_t id;
    resv_cancelled_t k;
    rvfx_id(id.id, 1u + next(in) % ROWS);
    if (op == 0) {
        (void)rvfx_send(&g_st, RESV_DROP, &id, sizeof id);
        return;
    }
    memcpy(k.id, id.id, 16);
    k.cancelled_utc = RVFX_NOW - next(in);
    (void)rvfx_send(&g_st, RESV_PUT_CANCELLED, &k, sizeof k);
}

static void one_step(input_t *in) {
    uint8_t op = next(in) % 9u;
    switch (op) {
    case 0: put_row(in); break;
    case 1: put_part(in, RESV_PUT_TEXT); break;
    case 2: put_part(in, RESV_REQUEST_TEXT); break;
    case 3: request(in); break;
    case 4: outcome(in, RESV_APPLY); break;
    case 5: outcome(in, RESV_FAIL); break;
    case 6: (void)rvfx_tick(&g_st); break;
    default: small_command(in, (uint8_t)(op - 7u)); break;
    }
}

static size_t blob_bytes_at(const resv_texts_t *t, size_t off) {
    size_t sum = RESV_BLOB_HEADER, f;
    for (f = 0; f < RESV_TEXT_FIELDS; f++) {
        sum += (size_t)t->pool[off + 18 + 2 * f] | ((size_t)t->pool[off + 19 + 2 * f] << 8);
    }
    return sum;
}

static void check_invariants(void) {
    size_t used = 0, off = 0, blobs = 0, i;
    for (i = 0; i < RESV_CAP; i++) {
        if ((g_st.core.rec[i].flags & RESV_REC_USED) != 0) used++;
    }
    require(used == g_st.core.n_records);
    while (off < g_st.texts.used) {
        off += blob_bytes_at(&g_st.texts, off);
        blobs++;
    }
    require(off == g_st.texts.used && blobs == g_st.texts.n_blobs);
    for (i = 0; i < RESV_CHANGES_CAP; i++) require(g_st.core.change[i].state <= RESV_CHANGE_FAILED);
}

static void check_replay(void) {
    size_t i;
    memset(&g_again.core, 0, sizeof g_again.core);
    memset(&g_again.texts, 0, sizeof g_again.texts);
    for (i = 0; i < g_n_log; i++) {
        resv_fold(&g_again.core, &g_log[i]);
        resv_texts_fold(&g_again.texts, &g_log[i]);
    }
    require(memcmp(&g_again.core, &g_st.core, sizeof g_st.core) == 0);
    require(memcmp(&g_again.texts, &g_st.texts, sizeof g_st.texts) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    input_t in = {data, size, 0};
    unsigned steps;
    rvfx_reset(&g_st);
    require(rvfx_add_event(&g_st, 1, RVFX_EVENT_START, RVFX_EVENT_END));
    rvfx_record(g_log, LOG_CAP, &g_n_log);
    (void)rvfx_seed_row(&g_st, 1, 1, "booth-1");
    for (steps = 0; steps < STEPS && in.at < in.size; steps++) {
        one_step(&in);
        check_invariants();
    }
    if (g_n_log < LOG_CAP) check_replay();
    return 0;
}
