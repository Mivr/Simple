#ifndef LIB_MOD_OUTCALL_TESTS_OUTCALL_CODEC_H
#define LIB_MOD_OUTCALL_TESTS_OUTCALL_CODEC_H

#include <stdint.h>

#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evdecl/evdecl.h"

uint8_t outcall_codec_outcome(uint8_t driver_outcome, uint16_t status);

extern const ev_module outcall_codec_module;

#endif
