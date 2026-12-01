#include "systems/club/staff/contracts/src/contracts_internal.h"

static const uint64_t FNV_OFFSET = 14695981039346656037u;
static const uint64_t FNV_PRIME = 1099511628211u;

enum { BITS_PER_BYTE = 8, WIDE_BYTES = 8, WORD_BYTES = 4 };

bool contracts_row_before(const contracts_row_t *left, const contracts_row_t *right) {
    if (left->start_utc != right->start_utc) return left->start_utc < right->start_utc;
    if (left->person != right->person) return left->person < right->person;
    if (left->position != right->position) return left->position < right->position;
    return left->slot < right->slot;
}

uint64_t contracts_hash_start(void) {
    return FNV_OFFSET;
}

static uint64_t mix_byte(uint64_t hash, uint8_t byte) {
    return (hash ^ byte) * FNV_PRIME;
}

static uint64_t mix_little_endian(uint64_t hash, uint64_t value, int bytes) {
    int index;
    for (index = 0; index < bytes; index++) hash = mix_byte(hash, (uint8_t)(value >> (BITS_PER_BYTE * index)));
    return hash;
}

uint64_t contracts_hash_row(uint64_t hash, const contracts_row_t *row) {
    hash = mix_little_endian(hash, (uint64_t)row->start_utc, WIDE_BYTES);
    hash = mix_little_endian(hash, (uint64_t)row->end_utc, WIDE_BYTES);
    hash = mix_little_endian(hash, row->person, WORD_BYTES);
    hash = mix_byte(hash, row->position);
    return mix_byte(hash, row->slot);
}

uint64_t contracts_staged_hash(const contracts_slice_t *slice) {
    uint64_t hash = contracts_hash_start();
    uint32_t index;
    for (index = 0; index < slice->n_staged && index < CONTRACTS_STAGING_CAP; index++) {
        hash = contracts_hash_row(hash, &slice->staging[index]);
    }
    return hash;
}
