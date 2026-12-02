#include <stdint.h>

#include "lib/rt/rawfile/src/rawfile_internal.h"

uint16_t rawfile_load16(const unsigned char *bytes) {
    return (uint16_t)((unsigned)bytes[0] | ((unsigned)bytes[1] << 8));
}

uint32_t rawfile_load32(const unsigned char *bytes) {
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

uint64_t rawfile_load64(const unsigned char *bytes) {
    return (uint64_t)rawfile_load32(bytes) | ((uint64_t)rawfile_load32(bytes + 4) << 32);
}

void rawfile_store16(unsigned char *bytes, uint16_t value) {
    bytes[0] = (unsigned char)(value & 0xFFu);
    bytes[1] = (unsigned char)(value >> 8);
}

void rawfile_store32(unsigned char *bytes, uint32_t value) {
    bytes[0] = (unsigned char)(value & 0xFFu);
    bytes[1] = (unsigned char)((value >> 8) & 0xFFu);
    bytes[2] = (unsigned char)((value >> 16) & 0xFFu);
    bytes[3] = (unsigned char)(value >> 24);
}

void rawfile_store64(unsigned char *bytes, uint64_t value) {
    rawfile_store32(bytes, (uint32_t)(value & 0xFFFFFFFFu));
    rawfile_store32(bytes + 4, (uint32_t)(value >> 32));
}

bool rawfile_aligned(const void *pointer) {
    return pointer != NULL && (uintptr_t)pointer % RAWFILE_ALIGN == 0;
}

uint64_t rawfile_round8(uint64_t value) {
    return (value + 7u) & ~(uint64_t)7u;
}

bool rawfile_all_zero(const unsigned char *bytes, uint64_t from, uint64_t until) {
    uint64_t index;
    for (index = from; index < until; index++) {
        if (bytes[index] != 0) return false;
    }
    return true;
}

rawfile_rc rawfile_rc_of(ports_kfs_err_t err) {
    if (err == PORTS_KFS_OK) return RAWFILE_OK;
    if (err == PORTS_KFS_E_NO_SPACE) return RAWFILE_NO_SPACE;
    if (err == PORTS_KFS_E_NAME) return RAWFILE_ARG;
    return RAWFILE_IO;
}
