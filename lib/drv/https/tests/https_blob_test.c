#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/https/tests/fixture.h"

enum { FILLER_BYTES = 3 * 1024 * 1024 + 512 * 1024 };

static unsigned char large[HTTPS_BODY_MAX];
static unsigned char filler[FILLER_BYTES];

static void make_large(size_t len) {
    for (size_t index = 0; index < len; index++) large[index] = (unsigned char)('a' + index % 23u);
}

static bool served_from(uint16_t kind, const fx_call *call, const fx_script *script) {
    fx_next = *script;
    if (!fx_take(kind, call, false)) return false;
    https_fx_turn();
    return https_fx_run();
}

static bool stored_matches(uint8_t subsystem, size_t len) {
    const outcall_answered *fixed = https_fx_answer(subsystem);
    const io_blob_stored *stored = &fx_books[subsystem].last_stored;
    if (stored->outcome != IO_STORED_OK || stored->source != IO_SOURCE_DRIVER || stored->bytes != len) return false;
    return stored->stream == fixed->go_seq && memcmp(stored->hash, fixed->blob_hash, IO_HASH_BYTES) == 0;
}

static bool blob_holds(uint8_t subsystem, size_t len) {
    const outcall_answered *fixed = https_fx_answer(subsystem);
    uint32_t bytes = 0;
    const unsigned char *window;
    if (fixed->in_blob != 1 || fixed->body_bytes != 0 || fx_books[subsystem].last.len != OUTCALL_ANSWERED_BYTES) return false;
    if (!stored_matches(subsystem, len)) return false;
    window = blobs_window(&https_fx_store, fixed->blob_hash, &bytes);
    return window != NULL && bytes == len && memcmp(window, large, len) == 0;
}

static void t_a_body_above_the_inline_maximum_goes_to_the_asking_subsystem(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    make_large(100000);
    call = fx_get("alpha.example", 1);
    call.answer_max = HTTPS_BODY_MAX;
    CHECK(test, served_from(SECOND_REQUEST, &call, &(fx_script){.outcome = HTTPS_ANSWERED, .status = 200, .exchanged = 1,
                                                                 .body = large, .body_len = 100000}));
    CHECK(test, fx_answer_is(SECOND, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, fx_books[SECOND].stored, 1);
    CHECK(test, blob_holds(SECOND, 100000));
    CHECK_EQ_U64(test, fx_books[FIRST].answered + fx_books[FIRST].stored, 0);
    CHECK_EQ_U64(test, fx_wire.capacity, HTTPS_BODY_MAX);
    CHECK_EQ_U64(test, fx_blob_files(), 1);
}

static void t_the_inline_maximum_stays_inline_and_one_more_byte_is_a_blob(ctest_t *test) {
    fx_call call;
    fx_script script = fx_bytes(200, large, HTTPS_INLINE_MAX);
    CHECK(test, https_fx_start());
    make_large(HTTPS_INLINE_MAX + 1u);
    call = fx_get("alpha.example", 2);
    call.answer_max = HTTPS_INLINE_MAX + 1u;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_ANSWERED, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->body_bytes, HTTPS_INLINE_MAX);
    CHECK(test, core_str_eq(fx_answer_tail(FIRST), (core_str_t){(const char *)large, HTTPS_INLINE_MAX}));
    script = fx_bytes(200, large, HTTPS_INLINE_MAX + 1u);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, blob_holds(FIRST, HTTPS_INLINE_MAX + 1u));
    CHECK_EQ_U64(test, fx_wire.capacity, HTTPS_INLINE_MAX + 1u);
}

static void t_to_blob_stores_even_an_empty_body(ctest_t *test) {
    fx_call call;
    fx_script script = fx_bytes(200, large, 10);
    CHECK(test, https_fx_start());
    make_large(10);
    call = fx_get("alpha.example", 3);
    call.to_blob = 1;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, blob_holds(FIRST, 10));
    CHECK_EQ_U64(test, fx_wire.capacity, HTTPS_BODY_MAX);
    script = fx_bytes(200, large, 0);
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, blob_holds(FIRST, 0));
}

static void t_the_largest_body_goes_to_a_blob(ctest_t *test) {
    fx_call call;
    fx_script script = fx_bytes(200, large, HTTPS_BODY_MAX);
    CHECK(test, https_fx_start());
    make_large(HTTPS_BODY_MAX);
    call = fx_get("alpha.example", 4);
    call.answer_max = UINT32_MAX;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, blob_holds(FIRST, HTTPS_BODY_MAX));
    CHECK(test, fx_work_zero());
}

static void t_a_body_above_answer_max_is_too_large(ctest_t *test) {
    fx_call call;
    CHECK(test, https_fx_start());
    call = fx_get("alpha.example", 5);
    call.answer_max = 70000;
    CHECK(test, https_fx_serve(&call, &(fx_script){.outcome = HTTPS_TOO_LARGE, .exchanged = 1}));
    CHECK_EQ_U64(test, fx_wire.capacity, 70000);
    CHECK(test, fx_answer_is(FIRST, HTTPS_TOO_LARGE, 1));
    CHECK_EQ_U64(test, fx_books[FIRST].last.len, OUTCALL_ANSWERED_BYTES);
    CHECK_EQ_U64(test, fx_blob_files(), 0);
}

static void t_a_blob_that_cannot_be_kept_is_no_room(ctest_t *test) {
    ports_kfs_t files;
    fx_call call;
    fx_script script = fx_bytes(207, large, HTTPS_BODY_MAX);
    CHECK(test, https_fx_start());
    make_large(HTTPS_BODY_MAX);
    files = simfs_port(&https_fx_blob_fs);
    CHECK_EQ_I64(test, files.ops->replace(files.ctx, https_fx_text("filler"), filler, sizeof filler, 0600), PORTS_KFS_OK);
    call = fx_get("alpha.example", 6);
    call.to_blob = 1;
    script.retry_after_s = 5;
    CHECK(test, https_fx_serve(&call, &script));
    CHECK(test, fx_answer_is(FIRST, HTTPS_NO_ROOM, 1));
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->status, 207);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->retry_after_s, 5);
    CHECK_EQ_U64(test, https_fx_answer(FIRST)->in_blob, 0);
    CHECK_EQ_U64(test, fx_books[FIRST].stored, 0);
    CHECK(test, fx_work_zero());
}

CTEST_SUITE("https_blob",
            {"a_body_above_the_inline_maximum_goes_to_the_asking_subsystem",
             t_a_body_above_the_inline_maximum_goes_to_the_asking_subsystem},
            {"the_inline_maximum_stays_inline_and_one_more_byte_is_a_blob",
             t_the_inline_maximum_stays_inline_and_one_more_byte_is_a_blob},
            {"to_blob_stores_even_an_empty_body", t_to_blob_stores_even_an_empty_body},
            {"the_largest_body_goes_to_a_blob", t_the_largest_body_goes_to_a_blob},
            {"a_body_above_answer_max_is_too_large", t_a_body_above_answer_max_is_too_large},
            {"a_blob_that_cannot_be_kept_is_no_room", t_a_blob_that_cannot_be_kept_is_no_room})
