/* Tests for ev.h: the record layout, ev_put and the round trip of every payload size. Public header only. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/ev/ev.h"
#include "ctest/ctest.h"

static void mk_type(ev_type_t *t, uint16_t id, uint8_t ver, uint16_t size) {
    t->id = id;
    t->ver = ver;
    t->cls = EV_DURABLE;
    t->rank = 3;
    t->payload = size;
    t->name = "x";
}

static void mk_payload(uint8_t *b, size_t n, unsigned salt) {
    size_t i;
    for (i = 0; i < n; i++) b[i] = (uint8_t)(0x40u + ((i * 13u + salt * 5u) & 0x3Fu));
}

static void t_layout_facts(ctest_t *t) {
    ev_type_t ty;
    ev_t e;
    uint8_t p[EV_PAYLOAD_BYTES];
    CHECK_EQ_U64(t, EV_PAYLOAD_BYTES, 72);
    CHECK_EQ_U64(t, sizeof(ev_hdr_t), 24);
    CHECK_EQ_U64(t, sizeof(ev_t), 96);
    CHECK_EQ_U64(t, offsetof(ev_hdr_t, type), 0);
    CHECK_EQ_U64(t, offsetof(ev_hdr_t, ver), 2);
    CHECK_EQ_U64(t, offsetof(ev_hdr_t, flags), 3);
    CHECK_EQ_U64(t, offsetof(ev_hdr_t, corr), 4);
    CHECK_EQ_U64(t, offsetof(ev_hdr_t, seq), 8);
    CHECK_EQ_U64(t, offsetof(ev_hdr_t, mono_ms), 16);
    CHECK_EQ_U64(t, offsetof(ev_t, h), 0);
    CHECK_EQ_U64(t, offsetof(ev_t, p), 24);
    CHECK_EQ_U64(t, sizeof e.p.b, 72);
    CHECK_EQ_U64(t, EV_DURABLE, 1);
    CHECK_EQ_U64(t, EV_SESSION, 2);
    CHECK_EQ_U64(t, EV_EPHEMERAL, 3);
    /* the payload really is the 72 bytes at offset 24 */
    mk_type(&ty, 7, 1, EV_PAYLOAD_BYTES);
    mk_payload(p, sizeof p, 1);
    memset(&e, 0, sizeof e);
    CHECK(t, ev_put(&e, &ty, p, sizeof p));
    CHECK_EQ_MEM(t, (const uint8_t *)&e + 24, 72, p, 72);
}

static void t_roundtrip_all_sizes(ctest_t *t) {
    size_t n;
    for (n = 0; n <= EV_PAYLOAD_BYTES; n++) {
        ev_type_t ty;
        ev_t e;
        uint8_t in[EV_PAYLOAD_BYTES], out[EV_PAYLOAD_BYTES + 8], want[EV_PAYLOAD_BYTES + 8];
        mk_type(&ty, (uint16_t)(100u + n), (uint8_t)(1u + n), (uint16_t)n);
        mk_payload(in, n, (unsigned)n);
        memset(&e, 0xA5, sizeof e);
        memset(out, 0x77, sizeof out);
        memset(want, 0x77, sizeof want);
        memcpy(want, in, n);
        CHECK(t, ev_put(&e, &ty, in, n));
        CHECK(t, ev_get(&e, &ty, out, n));
        CHECK_EQ_MEM(t, out, sizeof out, want, sizeof want); /* exactly n bytes written */
    }
}

static void t_put_sets_type_and_ver(ctest_t *t) {
    ev_type_t ty;
    ev_t e;
    uint8_t p[4] = {1, 2, 3, 4};
    mk_type(&ty, 0xBEEF, 0x9C, 4);
    memset(&e, 0xA5, sizeof e);
    CHECK(t, ev_put(&e, &ty, p, 4));
    CHECK_EQ_U64(t, e.h.type, 0xBEEF);
    CHECK_EQ_U64(t, e.h.ver, 0x9C);
    mk_type(&ty, 1, 0, 4);
    CHECK(t, ev_put(&e, &ty, p, 4));
    CHECK_EQ_U64(t, e.h.type, 1);
    CHECK_EQ_U64(t, e.h.ver, 0);
    mk_type(&ty, 0xFFFF, 0xFF, 4);
    CHECK(t, ev_put(&e, &ty, p, 4));
    CHECK_EQ_U64(t, e.h.type, 0xFFFF);
    CHECK_EQ_U64(t, e.h.ver, 0xFF);
}

static void t_put_zeroes_caller_fields(ctest_t *t) {
    ev_type_t ty;
    ev_t e;
    uint8_t p[8];
    mk_type(&ty, 9, 2, 8);
    mk_payload(p, 8, 3);
    memset(&e, 0xFF, sizeof e);
    CHECK(t, ev_put(&e, &ty, p, 8));
    CHECK_EQ_U64(t, e.h.flags, 0);
    CHECK_EQ_U64(t, e.h.corr, 0);
    CHECK_EQ_U64(t, e.h.seq, 0);
    CHECK_EQ_U64(t, e.h.mono_ms, 0);
    /* a reused record is reset by the next put */
    e.h.flags = 0x81;
    e.h.corr = 0x01020304u;
    e.h.seq = 77;
    e.h.mono_ms = 123456789ull;
    CHECK(t, ev_put(&e, &ty, p, 8));
    CHECK_EQ_U64(t, e.h.flags, 0);
    CHECK_EQ_U64(t, e.h.corr, 0);
    CHECK_EQ_U64(t, e.h.seq, 0);
    CHECK_EQ_U64(t, e.h.mono_ms, 0);
}

static void t_put_clears_unused_payload(ctest_t *t) {
    size_t n, i;
    for (n = 0; n <= EV_PAYLOAD_BYTES; n++) {
        ev_type_t ty;
        ev_t e;
        uint8_t in[EV_PAYLOAD_BYTES];
        mk_type(&ty, 20, 1, (uint16_t)n);
        mk_payload(in, n, 9);
        memset(&e, 0xFF, sizeof e);
        CHECK(t, ev_put(&e, &ty, in, n));
        CHECK_EQ_MEM(t, e.p.b, n, in, n);
        for (i = n; i < EV_PAYLOAD_BYTES; i++) CHECK_EQ_U64(t, e.p.b[i], 0);
    }
}

static void t_equal_puts_byte_identical(ctest_t *t) {
    size_t n;
    for (n = 0; n <= EV_PAYLOAD_BYTES; n++) {
        ev_type_t ty;
        ev_t a, b, c;
        uint8_t in[EV_PAYLOAD_BYTES];
        mk_type(&ty, 31, 4, (uint16_t)n);
        mk_payload(in, n, 2);
        memset(&a, 0x00, sizeof a);
        memset(&b, 0xFF, sizeof b);
        memset(&c, 0x5A, sizeof c);
        CHECK(t, ev_put(&a, &ty, in, n));
        CHECK(t, ev_put(&b, &ty, in, n));
        CHECK(t, ev_put(&c, &ty, in, n));
        CHECK_EQ_MEM(t, &a, sizeof a, &b, sizeof b);
        CHECK_EQ_MEM(t, &a, sizeof a, &c, sizeof c);
    }
}

static void t_different_inputs_differ(ctest_t *t) {
    ev_type_t t1, t2, t3;
    ev_t a, b;
    uint8_t p[8], q[8];
    mk_type(&t1, 5, 1, 8);
    mk_type(&t2, 6, 1, 8);
    mk_type(&t3, 5, 2, 8);
    mk_payload(p, 8, 1);
    memcpy(q, p, 8);
    q[7] ^= 1u;
    CHECK(t, ev_put(&a, &t1, p, 8));
    CHECK(t, ev_put(&b, &t2, p, 8));
    CHECK(t, memcmp(&a, &b, sizeof a) != 0); /* type id is recorded */
    CHECK(t, ev_put(&b, &t3, p, 8));
    CHECK(t, memcmp(&a, &b, sizeof a) != 0); /* version is recorded */
    CHECK(t, ev_put(&b, &t1, q, 8));
    CHECK(t, memcmp(&a, &b, sizeof a) != 0); /* last payload byte is recorded */
}

static void t_put_does_not_alias_payload(ctest_t *t) {
    ev_type_t ty;
    ev_t e;
    uint8_t p[16], keep[16], out[16];
    mk_type(&ty, 40, 1, 16);
    mk_payload(p, 16, 4);
    memcpy(keep, p, 16);
    CHECK(t, ev_put(&e, &ty, p, 16));
    memset(p, 0, 16); /* the event holds a copy */
    CHECK(t, ev_get(&e, &ty, out, 16));
    CHECK_EQ_MEM(t, out, 16, keep, 16);
}

CTEST_SUITE("ev_put",
    {"layout_facts", t_layout_facts},
    {"roundtrip_all_sizes", t_roundtrip_all_sizes},
    {"put_sets_type_and_ver", t_put_sets_type_and_ver},
    {"put_zeroes_caller_fields", t_put_zeroes_caller_fields},
    {"put_clears_unused_payload", t_put_clears_unused_payload},
    {"equal_puts_byte_identical", t_equal_puts_byte_identical},
    {"different_inputs_differ", t_different_inputs_differ},
    {"put_does_not_alias_payload", t_put_does_not_alias_payload})
