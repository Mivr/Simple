/* Tests for ev.h: every argument error of ev_put and ev_get, and zero-size payloads. Each test starts with a
 * successful control call, and a failure must leave the destination byte-for-byte untouched. */
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/ev/ev.h"
#include "ctest/ctest.h"

static void mk_type(ev_type_t *t, uint16_t id, uint8_t ver, uint16_t size) {
    t->id = id;
    t->ver = ver;
    t->cls = EV_EPHEMERAL;
    t->rank = 0;
    t->payload = size;
    t->name = "x";
}

static void t_put_null_args(ctest_t *t) {
    ev_type_t ty;
    ev_t e, ref;
    uint8_t p[4] = {1, 2, 3, 4};
    mk_type(&ty, 5, 1, 4);
    memset(&e, 0x3C, sizeof e);
    ref = e;
    CHECK(t, ev_put(&e, &ty, p, 4)); /* control */
    memset(&e, 0x3C, sizeof e);
    CHECK(t, !ev_put(&e, NULL, p, 4));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    CHECK(t, !ev_put(&e, &ty, NULL, 4));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    CHECK(t, !ev_put(NULL, &ty, p, 4));
    CHECK(t, !ev_put(NULL, NULL, NULL, 0));
}

static void t_put_size_mismatch(ctest_t *t) {
    ev_type_t ty;
    ev_t e, ref;
    uint8_t p[80];
    size_t ns[] = {0, 1, 3, 5, 72, 73, 80};
    size_t i;
    memset(p, 0x42, sizeof p);
    mk_type(&ty, 5, 1, 4);
    memset(&e, 0x3C, sizeof e);
    ref = e;
    CHECK(t, ev_put(&e, &ty, p, 4)); /* control */
    for (i = 0; i < sizeof ns / sizeof ns[0]; i++) {
        memset(&e, 0x3C, sizeof e);
        CHECK(t, !ev_put(&e, &ty, p, ns[i]));
        CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    }
    /* n == 0 with a payload type of size > 0 fails even with a NULL payload */
    CHECK(t, !ev_put(&e, &ty, NULL, 0));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
}

static void t_put_oversize_type(ctest_t *t) {
    ev_type_t ok, big;
    ev_t e, ref;
    uint8_t p[96];
    memset(p, 0x42, sizeof p);
    mk_type(&ok, 5, 1, EV_PAYLOAD_BYTES);
    memset(&e, 0x3C, sizeof e);
    ref = e;
    CHECK(t, ev_put(&e, &ok, p, EV_PAYLOAD_BYTES)); /* control: 72 is fine */
    mk_type(&big, 5, 1, EV_PAYLOAD_BYTES + 1);
    memset(&e, 0x3C, sizeof e);
    CHECK(t, !ev_put(&e, &big, p, EV_PAYLOAD_BYTES + 1));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    CHECK(t, !ev_put(&e, &big, p, EV_PAYLOAD_BYTES));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    mk_type(&big, 5, 1, 96);
    CHECK(t, !ev_put(&e, &big, p, 96));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    mk_type(&big, 5, 1, 0xFFFF);
    CHECK(t, !ev_put(&e, &big, p, 0xFFFF));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
}

static void t_put_reserved_id(ctest_t *t) {
    ev_type_t ok, zero;
    ev_t e, ref;
    uint8_t p[4] = {1, 2, 3, 4};
    mk_type(&ok, 1, 1, 4);
    memset(&e, 0x3C, sizeof e);
    ref = e;
    CHECK(t, ev_put(&e, &ok, p, 4)); /* control */
    mk_type(&zero, 0, 1, 4);
    memset(&e, 0x3C, sizeof e);
    CHECK(t, !ev_put(&e, &zero, p, 4));
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
}

static void t_get_null_args(ctest_t *t) {
    ev_type_t ty;
    ev_t e;
    uint8_t p[4] = {1, 2, 3, 4}, out[4], ref[4];
    mk_type(&ty, 5, 1, 4);
    CHECK(t, ev_put(&e, &ty, p, 4));
    memset(out, 0x99, 4);
    memcpy(ref, out, 4);
    CHECK(t, ev_get(&e, &ty, out, 4)); /* control */
    memset(out, 0x99, 4);
    CHECK(t, !ev_get(&e, NULL, out, 4));
    CHECK_EQ_MEM(t, out, 4, ref, 4);
    CHECK(t, !ev_get(NULL, &ty, out, 4));
    CHECK_EQ_MEM(t, out, 4, ref, 4);
    CHECK(t, !ev_get(&e, &ty, NULL, 4));
    CHECK(t, !ev_get(NULL, NULL, NULL, 0));
}

static void t_get_oversize_and_reserved(ctest_t *t) {
    ev_type_t ok, big, zero;
    ev_t e;
    uint8_t p[8], out[96], ref[96];
    mk_type(&ok, 200, 1, 8);
    memset(p, 0x42, sizeof p);
    CHECK(t, ev_put(&e, &ok, p, 8));
    memset(out, 0x99, sizeof out);
    memcpy(ref, out, sizeof out);
    CHECK(t, ev_get(&e, &ok, out, 8)); /* control */
    memset(out, 0x99, sizeof out);
    /* same id and version as the event, but a type claiming more than 72 bytes */
    mk_type(&big, 200, 1, EV_PAYLOAD_BYTES + 1);
    CHECK(t, !ev_get(&e, &big, out, EV_PAYLOAD_BYTES + 1));
    CHECK_EQ_MEM(t, out, sizeof out, ref, sizeof ref);
    mk_type(&big, 200, 1, 96);
    CHECK(t, !ev_get(&e, &big, out, 96));
    CHECK_EQ_MEM(t, out, sizeof out, ref, sizeof ref);
    /* an event with type 0 (never produced by ev_put) is not readable with a type of id 0 */
    mk_type(&zero, 0, 1, 8);
    e.h.type = 0;
    e.h.ver = 1;
    CHECK(t, !ev_get(&e, &zero, out, 8));
    CHECK_EQ_MEM(t, out, sizeof out, ref, sizeof ref);
}

static void t_zero_size_payloads(ctest_t *t) {
    ev_type_t ty, o;
    ev_t e, ref;
    uint8_t dirty[4], keep[4];
    mk_type(&ty, 77, 2, 0);
    memset(&e, 0xFF, sizeof e);
    CHECK(t, ev_put(&e, &ty, NULL, 0));
    CHECK_EQ_U64(t, e.h.type, 77);
    CHECK_EQ_U64(t, e.h.ver, 2);
    CHECK_EQ_U64(t, e.p.b[0], 0);
    CHECK_EQ_U64(t, e.p.b[71], 0);
    ref = e;
    CHECK(t, ev_get(&e, &ty, NULL, 0));
    memset(dirty, 0x66, 4);
    memcpy(keep, dirty, 4);
    CHECK(t, ev_get(&e, &ty, dirty, 0));
    CHECK_EQ_MEM(t, dirty, 4, keep, 4);
    CHECK(t, ev_put(&e, &ty, dirty, 0)); /* a non-NULL payload of size 0 is not read */
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    CHECK_EQ_MEM(t, &e, sizeof e, &ref, sizeof ref);
    /* size mismatch against a zero-size type */
    memset(&e, 0xFF, sizeof e);
    CHECK(t, ev_put(&e, &ty, NULL, 0));
    memset(dirty, 0x66, 4);
    CHECK(t, !ev_get(&e, &ty, dirty, 1));
    CHECK_EQ_MEM(t, dirty, 4, keep, 4);
    mk_type(&o, 77, 2, 1);
    CHECK(t, !ev_get(&e, &o, NULL, 0)); /* n != t->payload */
    CHECK(t, !ev_put(&e, &o, NULL, 0));
}

CTEST_SUITE("ev_args",
    {"put_null_args", t_put_null_args},
    {"put_size_mismatch", t_put_size_mismatch},
    {"put_oversize_type", t_put_oversize_type},
    {"put_reserved_id", t_put_reserved_id},
    {"get_null_args", t_get_null_args},
    {"get_oversize_and_reserved", t_get_oversize_and_reserved},
    {"zero_size_payloads", t_zero_size_payloads})
