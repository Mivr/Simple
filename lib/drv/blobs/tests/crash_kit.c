#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/tests/crash_kit.h"

static unsigned char durable[CRASH_PART];
static unsigned char durable_hash[IO_HASH_BYTES];
static unsigned char stream_bytes[CRASH_PARTS * CRASH_PART];
static unsigned char stream_hash[IO_HASH_BYTES];
static unsigned char body[CRASH_BODY];
static unsigned char body_hash[IO_HASH_BYTES];

bool crash_prepare(void) {
    fx_reset();
    if (!fx_start()) return false;
    if (!fx_part(INK, CRASH_DURABLE_STREAM, 0, CRASH_PART) || !fx_close(INK, CRASH_DURABLE_STREAM, 1, CRASH_PART)) return false;
    fx_content(CRASH_DURABLE_STREAM, 0, CRASH_PART, durable);
    fx_hash(durable, CRASH_PART, durable_hash);
    fx_content(CRASH_STREAM, 0, sizeof stream_bytes, stream_bytes);
    fx_hash(stream_bytes, sizeof stream_bytes, stream_hash);
    fx_content(CRASH_BODY_SEED, 0, sizeof body, body);
    fx_hash(body, sizeof body, body_hash);
    return fx_run() && fx_queued(INK) == 0;
}

void crash_parts(uint32_t from) {
    for (uint32_t index = from; index < CRASH_PARTS; index++) (void)fx_part(INK, CRASH_STREAM, index, CRASH_PART);
}

void crash_close(void) {
    (void)fx_close(INK, CRASH_STREAM, CRASH_PARTS, CRASH_PARTS * CRASH_PART);
}

bool crash_put(void) {
    unsigned char hash[IO_HASH_BYTES];
    blobs_put_request put = {.system = INK, .kind = KIND_STORED, .source = IO_SOURCE_DRIVER, .stream = CRASH_STREAM,
                             .bytes = body, .len = sizeof body};
    return blobs_put(&fx_store, &put, hash);
}

bool crash_stream_durable(void) {
    return fx_file_is(stream_hash, stream_bytes, sizeof stream_bytes);
}

bool crash_body_durable(void) {
    return fx_file_is(body_hash, body, sizeof body);
}

static bool directory_sound(void) {
    fx_census census = fx_count_files();
    return census.stagings == 0 && census.unsound == 0 && fx_bad_names == 0;
}

static bool answers_were_durable(bool pushed_stream, bool pushed_body) {
    if (!simfs_revive(&fx_blob_fs)) return false;
    if (pushed_stream && !crash_stream_durable()) return false;
    return !pushed_body || crash_body_durable();
}

bool crash_recovered(bool pushed_stream, bool pushed_body) {
    if (!answers_were_durable(pushed_stream, pushed_body)) return false;
    if (!fx_restart() || !directory_sound()) return false;
    if (!fx_reads_right(durable_hash, durable, CRASH_PART)) return false;
    crash_parts(0);
    crash_close();
    if (!crash_put() || fx_queued(INK) != 2) return false;
    if (!fx_reads_right(stream_hash, stream_bytes, sizeof stream_bytes)) return false;
    return fx_reads_right(body_hash, body, sizeof body) && directory_sound();
}
