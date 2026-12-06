#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/tests/rawfile_resolve_model.h"
#include "lib/rt/rawfile/tests/rawfile_side.h"

enum {
    MODEL_HEADER = 64,
    MODEL_HEAD_AT = 16,
    MODEL_PAYLOAD_AT = 48,
    MODEL_LARGEST_PAYLOAD = 65504,
    MODEL_EVENT_TYPE = 1
};

static uint64_t load(const unsigned char *bytes, uint32_t count) {
    uint64_t value = 0;
    uint32_t index;
    for (index = count; index > 0; index--) value = (value << 8) | bytes[index - 1u];
    return value;
}

static uint32_t load_crc(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint32_t model_origin_bytes(const rawfile_record *record) {
    if (record->head.len > MODEL_LARGEST_PAYLOAD) return 0;
    return MODEL_PAYLOAD_AT + (record->head.len + 7u) / 8u * 8u;
}

uint64_t model_origin_end(const rawfile_record *record) {
    uint32_t want = model_origin_bytes(record);
    if (want == 0 || record->origin.offset > UINT64_MAX - want) return UINT64_MAX;
    return record->origin.offset + want;
}

static bool placed(const model_image *image, const rawfile_record *record) {
    uint64_t limit = record->group < image->synced_end ? record->group : image->synced_end;
    uint64_t offset = record->origin.offset;
    uint32_t want = model_origin_bytes(record);
    if (want == 0 || offset < MODEL_HEADER || offset % 8u != 0) return false;
    return offset <= limit && want <= limit - offset;
}

static bool frame_names(const unsigned char *origin, const rawfile_record *record, uint32_t want) {
    if (load(origin + 4, 4) != want || origin[10] != MODEL_EVENT_TYPE || origin[11] != 0) return false;
    if (load(origin + 12, 4) != 0 || record->origin.system == 0) return false;
    return load(origin + 8, 2) == record->origin.system;
}

static bool head_names(const unsigned char *origin, const rawfile_record *record, uint32_t want) {
    uint64_t time_bits = load(origin + MODEL_HEAD_AT + 24, 8);
    int64_t time_us;
    uint32_t index;
    memcpy(&time_us, &time_bits, sizeof time_us);
    if (load(origin + MODEL_HEAD_AT, 4) != record->head.len || load(origin + MODEL_HEAD_AT + 6, 2) != 0) return false;
    if (load(origin + MODEL_HEAD_AT + 8, 8) != record->origin.seq || time_us != record->head.time_us) return false;
    for (index = MODEL_PAYLOAD_AT + record->head.len; index < want; index++) {
        if (origin[index] != 0) return false;
    }
    return true;
}

static bool content_same(const unsigned char *origin, const rawfile_record *record, uint32_t want) {
    uint32_t crc = load_crc(origin);
    if (crc != side_crc32c(origin + 4, want - 4u)) return false;
    if (record->payload == NULL) return crc == record->origin.crc;
    return memcmp(record->payload, origin + MODEL_PAYLOAD_AT, record->head.len) == 0;
}

rawfile_rc model_resolve(const model_image *image, const rawfile_record *record) {
    uint32_t want = model_origin_bytes(record);
    const unsigned char *origin;
    if (!placed(image, record)) return RAWFILE_CORRUPT;
    if (model_origin_end(record) > image->size) return RAWFILE_IO;
    origin = image->bytes + record->origin.offset;
    if (!frame_names(origin, record, want) || !head_names(origin, record, want)) return RAWFILE_CORRUPT;
    return content_same(origin, record, want) ? RAWFILE_OK : RAWFILE_CORRUPT;
}
