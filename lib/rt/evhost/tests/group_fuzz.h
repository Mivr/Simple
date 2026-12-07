#ifndef LIB_RT_EVHOST_TESTS_GROUP_FUZZ_H
#define LIB_RT_EVHOST_TESTS_GROUP_FUZZ_H

#include <stddef.h>
#include <stdint.h>

void group_fuzz_one(uint16_t group_steps, uint32_t bound, const uint8_t *data, size_t size);

#endif
