/* Tests for simrng.h: the ports_random_t adapter. Bytes are successive u64 outputs, little-endian; a tail
 * draws a whole output; len 0 draws nothing; error statuses; no write outside [buf, buf+len). Public header
 * only. */
#include <stdint.h>
#include <string.h>

#include "lib/sim/simrng/simrng.h"
#include "ctest/ctest.h"

#define GUARD 8u
#define GB 0xA7u

static ports_random_err_t fill(ports_random_t p, void *buf, size_t len) {
    return p.ops->fill(p.ctx, buf, len);
}

static void le_bytes(uint64_t v, uint8_t *out) {
    size_t i;
    for (i = 0; i < 8; i++) out[i] = (uint8_t)(v >> (8u * i));
}

static void t_fill_one_byte(ctest_t *t) {
    simrng_t a = {{0}};
    ports_random_t pa;
    simrng_seed(&a, 1);
    pa = simrng_port(&a);
    {
        uint8_t one = GB;
        CHECK_EQ_I64(t, fill(pa, &one, 1), PORTS_RANDOM_OK);
    }
}

static void t_fill_is_u64_stream_little_endian(ctest_t *t) {
    simrng_t r = {{0}}, mirror = {{0}};
    uint8_t buf[GUARD + 32 + GUARD], want[8];
    size_t i, k;
    simrng_seed(&r, 2025);
    mirror = r;
    memset(buf, GB, sizeof buf);
    CHECK_EQ_I64(t, fill(simrng_port(&r), buf + GUARD, 32), PORTS_RANDOM_OK);
    for (k = 0; k < 4; k++) {
        le_bytes(simrng_u64(&mirror), want);
        CHECK_EQ_MEM(t, buf + GUARD + 8 * k, 8, want, 8);
    }
    for (i = 0; i < GUARD; i++) {
        CHECK_EQ_U64(t, buf[i], GB);
        CHECK_EQ_U64(t, buf[GUARD + 32 + i], GB);
    }
    CHECK_EQ_U64(t, simrng_u64(&r), simrng_u64(&mirror)); /* exactly 4 outputs consumed */
}

static void t_known_bytes_for_known_state(ctest_t *t) {
    /* state {1,2,3,4}: first outputs 11520 (0x2D00) then 0, then 1509978240 (0x5A007080) */
    static const uint8_t want[16] = {0x00, 0x2D, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    simrng_t r = {{1, 2, 3, 4}};
    uint8_t buf[16];
    uint8_t third[4];
    memset(buf, GB, sizeof buf);
    CHECK_EQ_I64(t, fill(simrng_port(&r), buf, 16), PORTS_RANDOM_OK);
    CHECK_EQ_MEM(t, buf, 16, want, 16);
    CHECK_EQ_I64(t, fill(simrng_port(&r), third, 4), PORTS_RANDOM_OK);
    CHECK_EQ_U64(t, third[0], 0x80);
    CHECK_EQ_U64(t, third[1], 0x70);
    CHECK_EQ_U64(t, third[2], 0x00);
    CHECK_EQ_U64(t, third[3], 0x5A);
}

static void t_tail_draws_whole_output(ctest_t *t) {
    static const size_t lens[] = {1, 2, 3, 5, 7, 8, 9, 15, 17};
    size_t k, i;
    for (k = 0; k < sizeof lens / sizeof lens[0]; k++) {
        simrng_t r = {{0}}, mirror = {{0}};
        uint8_t buf[GUARD + 24 + GUARD], want[8];
        size_t len = lens[k], words = (len + 7) / 8, w;
        simrng_seed(&r, 50 + k);
        mirror = r;
        memset(buf, GB, sizeof buf);
        CHECK_EQ_I64(t, fill(simrng_port(&r), buf + GUARD, len), PORTS_RANDOM_OK);
        for (w = 0; w < words; w++) {
            size_t n = (len - 8 * w < 8) ? len - 8 * w : 8;
            le_bytes(simrng_u64(&mirror), want);
            CHECK_EQ_MEM(t, buf + GUARD + 8 * w, n, want, n);
        }
        for (i = 0; i < GUARD; i++) CHECK_EQ_U64(t, buf[i], GB);
        for (i = len; i < 24 + GUARD; i++) CHECK_EQ_U64(t, buf[GUARD + i], GB);
        CHECK_EQ_U64(t, simrng_u64(&r), simrng_u64(&mirror)); /* words outputs consumed */
    }
}

static void t_chunking(ctest_t *t) {
    simrng_t a = {{0}}, b = {{0}};
    uint8_t one[16], two[16];
    simrng_seed(&a, 8);
    b = a;
    CHECK_EQ_I64(t, fill(simrng_port(&a), one, 16), PORTS_RANDOM_OK);
    CHECK_EQ_I64(t, fill(simrng_port(&b), two, 8), PORTS_RANDOM_OK);
    CHECK_EQ_I64(t, fill(simrng_port(&b), two + 8, 8), PORTS_RANDOM_OK);
    CHECK_EQ_MEM(t, one, 16, two, 16);
    /* 3 + 5 uses two outputs: its second chunk is the low bytes of the SECOND output */
    {
        simrng_t c = {{0}}, m = {{0}};
        uint8_t w1[8], w2[8], buf[5];
        simrng_seed(&c, 8);
        m = c;
        CHECK_EQ_I64(t, fill(simrng_port(&c), buf, 3), PORTS_RANDOM_OK);
        CHECK_EQ_I64(t, fill(simrng_port(&c), buf, 5), PORTS_RANDOM_OK);
        le_bytes(simrng_u64(&m), w1);
        le_bytes(simrng_u64(&m), w2);
        CHECK_EQ_MEM(t, buf, 5, w2, 5);
        CHECK_EQ_U64(t, simrng_u64(&c), simrng_u64(&m));
    }
}

static void t_len_zero(ctest_t *t) {
    simrng_t r = {{0}}, copy = {{0}};
    uint8_t b = GB;
    simrng_seed(&r, 4);
    copy = r;
    CHECK_EQ_I64(t, fill(simrng_port(&r), &b, 0), PORTS_RANDOM_OK);
    CHECK_EQ_I64(t, fill(simrng_port(&r), NULL, 0), PORTS_RANDOM_OK);
    CHECK_EQ_U64(t, b, GB);
    CHECK_EQ_U64(t, simrng_u64(&r), simrng_u64(&copy));
}

static void t_buf_null(ctest_t *t) {
    simrng_t r = {{0}}, copy = {{0}};
    simrng_seed(&r, 4);
    copy = r;
    CHECK_EQ_I64(t, fill(simrng_port(&r), NULL, 1), PORTS_RANDOM_E_ARG);
    CHECK_EQ_I64(t, fill(simrng_port(&r), NULL, 100), PORTS_RANDOM_E_ARG);
    CHECK_EQ_U64(t, simrng_u64(&r), simrng_u64(&copy)); /* nothing drawn */
    CHECK(t, copy.s[0] != 0 || copy.s[1] != 0);
    {
        uint8_t b[3];
        CHECK_EQ_I64(t, fill(simrng_port(&r), b, 3), PORTS_RANDOM_OK); /* a valid call still works */
    }
}

static void t_ctx_null(ctest_t *t) {
    ports_random_t p = simrng_port(NULL);
    uint8_t buf[4];
    memset(buf, GB, sizeof buf);
    CHECK_EQ_I64(t, fill(p, buf, 4), PORTS_RANDOM_E_FAIL);
    CHECK_EQ_U64(t, buf[0], GB);
    CHECK_EQ_U64(t, buf[3], GB);
    CHECK_EQ_I64(t, fill(p, NULL, 0), PORTS_RANDOM_E_FAIL); /* no valid ctx: even len 0 fails */
    {
        simrng_t r = {{0}};
        simrng_seed(&r, 1);
        CHECK(t, r.s[0] != 0 || r.s[1] != 0);
    }
}

static void t_bytes_not_degenerate(ctest_t *t) {
    simrng_t r = {{0}};
    static uint8_t buf[256], seen[256];
    size_t i, distinct = 0;
    simrng_seed(&r, 31);
    memset(seen, 0, sizeof seen);
    CHECK_EQ_I64(t, fill(simrng_port(&r), buf, sizeof buf), PORTS_RANDOM_OK);
    for (i = 0; i < sizeof buf; i++) seen[buf[i]] = 1;
    for (i = 0; i < 256; i++) distinct += seen[i];
    CHECK(t, distinct > 100);
}

CTEST_SUITE("simrng_port",
    { "fill_one_byte", t_fill_one_byte },
    { "fill_is_u64_stream_little_endian", t_fill_is_u64_stream_little_endian },
    { "known_bytes_for_known_state", t_known_bytes_for_known_state },
    { "tail_draws_whole_output", t_tail_draws_whole_output },
    { "chunking", t_chunking },
    { "len_zero", t_len_zero },
    { "buf_null", t_buf_null },
    { "ctx_null", t_ctx_null },
    { "bytes_not_degenerate", t_bytes_not_degenerate })
