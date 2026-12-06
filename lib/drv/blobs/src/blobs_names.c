#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/blobs/src/blobs_internal.h"
#include "mbedtls/sha256.h"

enum { SHA256_NOT_224 = 0, NIBBLE_BITS = 4, NIBBLE_MASK = 15, BYTE_DIGITS = 2, SYSTEM_DIGITS = 4, STREAM_DIGITS = 16 };

enum { SYSTEM_AT = 5, DASH_AT = 9, STREAM_AT = 10 };

static const char HEX_DIGITS[] = "0123456789abcdef";
static const char PART_PREFIX[] = "part-";
static const unsigned char NOTHING[1] = {0};

bool blobs_hash(const unsigned char *bytes, uint32_t len, unsigned char *hash) {
    const unsigned char *input = len == 0 ? NOTHING : bytes;
    if (input == NULL || hash == NULL) return false;
    return mbedtls_sha256(input, len, hash, SHA256_NOT_224) == 0;
}

static void put_hex(char *into, uint64_t value, uint32_t digits) {
    for (uint32_t index = 0; index < digits; index++) {
        uint32_t shift = (digits - 1u - index) * NIBBLE_BITS;
        into[index] = HEX_DIGITS[(value >> shift) & NIBBLE_MASK];
    }
}

core_str_t blobs_final_name(blobs_name *name, const unsigned char *hash) {
    for (uint32_t index = 0; index < IO_HASH_BYTES; index++) put_hex(&name->text[BYTE_DIGITS * index], hash[index], BYTE_DIGITS);
    name->text[BLOBS_FINAL_NAME_BYTES] = '\0';
    return (core_str_t){.ptr = name->text, .len = BLOBS_FINAL_NAME_BYTES};
}

core_str_t blobs_part_name(blobs_name *name, uint16_t system, uint64_t stream) {
    memcpy(name->text, PART_PREFIX, BLOBS_PART_PREFIX_BYTES);
    put_hex(&name->text[SYSTEM_AT], system, SYSTEM_DIGITS);
    name->text[DASH_AT] = '-';
    put_hex(&name->text[STREAM_AT], stream, STREAM_DIGITS);
    name->text[BLOBS_PART_NAME_BYTES] = '\0';
    return (core_str_t){.ptr = name->text, .len = BLOBS_PART_NAME_BYTES};
}

bool blobs_is_part_name(const char *text, uint32_t len) {
    return len >= BLOBS_PART_PREFIX_BYTES && memcmp(text, PART_PREFIX, BLOBS_PART_PREFIX_BYTES) == 0;
}

uint8_t blobs_row_taking(const blobs *store, uint16_t system, uint16_t kind, bool *is_close) {
    for (uint16_t index = 0; index < store->config.kind_count; index++) {
        const blobs_kinds *row = &store->kinds[index];
        if (row->system != system || row->stored_only) continue;
        *is_close = row->close_kind == kind;
        if (row->part_kind == kind || *is_close) return (uint8_t)index;
    }
    return BLOBS_NO_ROW;
}

uint8_t blobs_row_storing(const blobs *store, uint16_t system, uint16_t kind) {
    for (uint16_t index = 0; index < store->config.kind_count; index++) {
        if (store->kinds[index].system == system && store->kinds[index].stored_kind == kind) return (uint8_t)index;
    }
    return BLOBS_NO_ROW;
}
