#ifndef TOOLS_LOGGEN_SRC_LOGGEN_FORMAT_H
#define TOOLS_LOGGEN_SRC_LOGGEN_FORMAT_H

#include "tools/loggen/src/loggen_internal.h"

enum { LOGGEN_DIGITS_MAX = 24, LOGGEN_IBAN_PART_DIGITS = 8, LOGGEN_EIK_DIGITS = 8 };

uint64_t loggen_days_from_civil(uint64_t year, uint64_t month, uint64_t day);
void loggen_put_padded(core_buf_t *out, uint64_t value, uint32_t width);
void loggen_put_hex(core_buf_t *out, uint64_t value, uint32_t width);
void loggen_put_date(core_buf_t *out, uint64_t days);
void loggen_put_month(core_buf_t *out, uint64_t months);
void loggen_put_name(core_buf_t *out, uint64_t seed, uint64_t value);
void loggen_put_euro(core_buf_t *out, uint64_t seed, uint64_t value);
void loggen_put_uuid(core_buf_t *out, uint64_t index);
void loggen_put_booking_uuid(core_buf_t *out, uint64_t guest);
void loggen_put_time(core_buf_t *out, uint64_t value);
void loggen_put_iban(core_buf_t *out, uint64_t value);
void loggen_put_eik(core_buf_t *out, uint64_t value);
void loggen_put_md5(core_buf_t *out, uint64_t seed, uint64_t value);

#endif
