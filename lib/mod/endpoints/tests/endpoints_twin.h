#ifndef LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_TWIN_H
#define LIB_MOD_ENDPOINTS_TESTS_ENDPOINTS_TWIN_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/endpoints/tests/endpoints_bench.h"

enum { TWIN_MISMATCH = 0, TWIN_SILENT = 255 };

bool twin_open(call_address own, uint16_t system_number);
bool twin_open_front(void);
uint8_t twin_send(const bench_record *record);
uint8_t twin_step(const bench_record *record);

#endif
