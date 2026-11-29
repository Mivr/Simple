/* Tests for ev.h: ev_get checks (type id, version, size) and leaves `out` and the event untouched on failure. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/ev/ev.h"
#include "ctest/ctest.h"

static void mk_type(ev_type_t *t, uint16_t id, uint8_t ver, uint16_t size) {
    t->id = id;
    t->ver = ver;
    t->cls = EV_SESSION;
    t->rank = 1;
    t->payload = size;
    t->name = "x";
}

static void mk_payload(uint8_t *b, size_t n, unsigned salt) {
    size_t i;
    for (i = 0; i < n; i++) b[i] = (uint8_t)(0x40u + ((i * 13u + salt * 5u) & 0x3Fu));
}

static void t_mismatch_table(ctest_t *t) {
    /* event: id 10, ver 2, 8 bytes. rows: wanted id, ver, n (type payload == n). */
    static const struct { uint16_t id; uint8_t ver; uint16_t n; } rows[] = {
        {11, 2, 8}, {9, 2, 8}, {0x010A, 2, 8}, {10, 3, 8}, {10, 1, 8}, {10, 0, 8}, {10, 0x82, 8},
        {11, 3, 8}, {11, 2, 7}, {10, 3, 7}, {11, 3, 7}, {0, 0, 0}, {0xFFFF, 0xFF, 72},
    };
    ev_type_t good, bad;
    ev_t e;
    uint8_t in[8], out[80], ref[80];
    size_t i;
    mk_type(&good, 10, 2, 8);
    mk_payload(in, 8, 1);
    CHECK(t, ev_put(&e, &good, in, 8));
    memset(out, 0xEE, sizeof out);
    CHECK(t, ev_get(&e, &good, out, 8)); /* control */
    CHECK_EQ_MEM(t, out, 8, in, 8);
    for (i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        ev_t before = e;
        mk_type(&bad, rows[i].id, rows[i].ver, rows[i].n);
        memset(out, 0xEE, sizeof out);
        memcpy(ref, out, sizeof out);
        CHECK(t, !ev_get(&e, &bad, out, rows[i].n));
        CHECK_EQ_MEM(t, out, sizeof out, ref, sizeof ref);
        CHECK_EQ_MEM(t, &e, sizeof e, &before, sizeof before);
    }
    /* n different from t->payload, with the right id and version */
    {
        size_t ns[] = {0, 1, 7, 9, 72, 73, 1000};
        for (i = 0; i < sizeof ns / sizeof ns[0]; i++) {
            memset(out, 0xEE, sizeof out);
            memcpy(ref, out, sizeof out);
            CHECK(t, !ev_get(&e, &good, out, ns[i]));
            CHECK_EQ_MEM(t, out, sizeof out, ref, sizeof ref);
        }
    }
}

static void t_get_other_type_then_right_type(ctest_t *t) {
    ev_type_t a, b;
    ev_t ea, eb;
    uint8_t pa[4], pb[4], out[4];
    mk_type(&a, 1, 1, 4);
    mk_type(&b, 2, 1, 4);
    mk_payload(pa, 4, 1);
    mk_payload(pb, 4, 2);
    CHECK(t, ev_put(&ea, &a, pa, 4));
    CHECK(t, ev_put(&eb, &b, pb, 4));
    memset(out, 0, 4);
    CHECK(t, !ev_get(&ea, &b, out, 4));
    CHECK(t, !ev_get(&eb, &a, out, 4));
    CHECK(t, ev_get(&ea, &a, out, 4));
    CHECK_EQ_MEM(t, out, 4, pa, 4);
    CHECK(t, ev_get(&eb, &b, out, 4));
    CHECK_EQ_MEM(t, out, 4, pb, 4);
}

static void t_get_ignores_and_keeps_caller_fields(ctest_t *t) {
    ev_type_t ty;
    ev_t e, before;
    uint8_t in[12], out[12];
    mk_type(&ty, 300, 7, 12);
    mk_payload(in, 12, 6);
    CHECK(t, ev_put(&e, &ty, in, 12));
    e.h.flags = 0x81;
    e.h.corr = 0xDEADBEEFu;
    e.h.seq = 0x1122334455667788ull;
    e.h.mono_ms = 0x8877665544332211ull;
    before = e;
    CHECK(t, ev_get(&e, &ty, out, 12));
    CHECK_EQ_MEM(t, out, 12, in, 12);
    CHECK_EQ_MEM(t, &e, sizeof e, &before, sizeof before);
}

static void t_get_id_and_ver_extremes(ctest_t *t) {
    static const struct { uint16_t id; uint8_t ver; } c[] = {{1, 0}, {1, 255}, {0xFFFF, 0}, {0xFFFF, 255}, {0x0100, 1}, {0x0001, 1}};
    size_t i;
    for (i = 0; i < sizeof c / sizeof c[0]; i++) {
        ev_type_t ty, o;
        ev_t e;
        uint8_t in[5], out[5];
        mk_type(&ty, c[i].id, c[i].ver, 5);
        mk_payload(in, 5, (unsigned)i);
        CHECK(t, ev_put(&e, &ty, in, 5));
        memset(out, 0, 5);
        CHECK(t, ev_get(&e, &ty, out, 5));
        CHECK_EQ_MEM(t, out, 5, in, 5);
        mk_type(&o, (uint16_t)(c[i].id ^ 1u), c[i].ver, 5);
        CHECK(t, !ev_get(&e, &o, out, 5));
        mk_type(&o, c[i].id, (uint8_t)(c[i].ver ^ 1u), 5);
        CHECK(t, !ev_get(&e, &o, out, 5));
    }
}

static void t_get_writes_exactly_n(ctest_t *t) {
    size_t n;
    for (n = 0; n <= EV_PAYLOAD_BYTES; n += 9) {
        ev_type_t ty;
        ev_t e;
        uint8_t in[EV_PAYLOAD_BYTES], out[EV_PAYLOAD_BYTES + 16], want[EV_PAYLOAD_BYTES + 16];
        mk_type(&ty, 50, 1, (uint16_t)n);
        mk_payload(in, n, 8);
        CHECK(t, ev_put(&e, &ty, in, n));
        memset(out, 0xC3, sizeof out);
        memset(want, 0xC3, sizeof want);
        memcpy(want + 8, in, n);
        CHECK(t, ev_get(&e, &ty, out + 8, n));
        CHECK_EQ_MEM(t, out, sizeof out, want, sizeof want);
    }
}

static void t_get_after_tampered_header(ctest_t *t) {
    ev_type_t ty;
    ev_t e;
    uint8_t in[6], out[6], ref[6];
    mk_type(&ty, 60, 3, 6);
    mk_payload(in, 6, 1);
    CHECK(t, ev_put(&e, &ty, in, 6));
    memset(out, 0x11, 6);
    memcpy(ref, out, 6);
    e.h.type = 61;
    CHECK(t, !ev_get(&e, &ty, out, 6));
    CHECK_EQ_MEM(t, out, 6, ref, 6);
    e.h.type = 60;
    e.h.ver = 4;
    CHECK(t, !ev_get(&e, &ty, out, 6));
    CHECK_EQ_MEM(t, out, 6, ref, 6);
    e.h.ver = 3;
    CHECK(t, ev_get(&e, &ty, out, 6));
    CHECK_EQ_MEM(t, out, 6, in, 6);
}

CTEST_SUITE("ev_get",
    {"mismatch_table", t_mismatch_table},
    {"get_other_type_then_right_type", t_get_other_type_then_right_type},
    {"get_ignores_and_keeps_caller_fields", t_get_ignores_and_keeps_caller_fields},
    {"get_id_and_ver_extremes", t_get_id_and_ver_extremes},
    {"get_writes_exactly_n", t_get_writes_exactly_n},
    {"get_after_tampered_header", t_get_after_tampered_header})
