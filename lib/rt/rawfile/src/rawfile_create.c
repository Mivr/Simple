#include <stdint.h>
#include <string.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

static uint32_t put_begun_group(unsigned char *into, uint64_t value) {
    _Alignas(RAWFILE_ALIGN) unsigned char body[RAWFILE_BEGUN_BODY_BYTES];
    rawfile_commit_fields fields;
    ev_bytes begun;
    uint32_t record_bytes;
    memset(body, 0, sizeof body);
    rawfile_store16(body + 2, RAWFILE_IMPORT_BEGUN);
    begun.bytes = body;
    begun.len = sizeof body;
    begun.reserved = 0;
    record_bytes = rawfile_put_body(into, RAWFILE_FRAME_BYTES + RAWFILE_BEGUN_BODY_BYTES, RAWFILE_IMPORT, begun);
    fields.group_bytes = record_bytes;
    fields.records = 1;
    fields.group_number = 1;
    fields.file_value = value;
    rawfile_put_commit(into + record_bytes, &fields);
    return record_bytes + RAWFILE_COMMIT_BYTES;
}

static rawfile_rc create_checks(const rawfile_open_args *args) {
    if (args->group_max < RAWFILE_MIN_GROUP_BYTES || args->group_max > RAWFILE_MAX_GROUP_BYTES) return RAWFILE_ARG;
    if (args->buffer_bytes < (uint64_t)args->group_max + RAWFILE_COMMIT_BYTES) return RAWFILE_ARG;
    if (args->random.ops == NULL) return RAWFILE_ARG;
    return RAWFILE_OK;
}

rawfile_rc rawfile_create(const rawfile_open_args *args, uint64_t *size) {
    _Alignas(RAWFILE_ALIGN) unsigned char image[RAWFILE_CREATED_IMPORT_BYTES];
    unsigned char value[RAWFILE_VALUE_BYTES];
    uint32_t bytes = RAWFILE_HEADER_BYTES;
    rawfile_rc result = create_checks(args);
    if (result != RAWFILE_OK) return result;
    if (args->random.ops->fill(args->random.ctx, value, sizeof value) != PORTS_RANDOM_OK) return RAWFILE_IO;
    rawfile_header_build(image, args->group_max, value);
    if (args->import) bytes += put_begun_group(image + bytes, rawfile_load64(value));
    result = rawfile_rc_of(args->files.ops->replace(args->files.ctx, args->name, image, bytes, RAWFILE_FILE_MODE));
    if (result == RAWFILE_OK) *size = bytes;
    return result;
}
