#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/viva/joint/tests/vjoint.h"

enum { DATE_BYTES = 10, UUID_TAIL_DIGITS = 12, TEN = 10 };

static const char k_uuid_head[] = "5e1a0000-7c3d-4b2e-9f10-";

static void put_digits(core_buf_t *text, uint64_t value, size_t width) {
    char digits[24];
    size_t count = 0;
    do {
        digits[count++] = (char)('0' + value % TEN);
        value /= TEN;
    } while (value > 0 && count < sizeof digits);
    while (count < width && count < sizeof digits) digits[count++] = '0';
    while (count > 0) core_buf_put_char(text, digits[--count]);
}

size_t vj_local_text(int64_t utc, char out[VJ_LOCAL_TEXT + 1]) {
    core_buf_t text;
    int64_t local = utc + eutime_offset_s(utc, CLUB_UTC_OFFSET_S);
    int64_t of_day = local % VJ_DAY;
    if (!core_buf_init(&text, out, VJ_LOCAL_TEXT + 1)) return 0;
    text.len = eutime_day_to_text((int32_t)(local / VJ_DAY), out, VJ_LOCAL_TEXT + 1);
    core_buf_put_char(&text, 'T');
    put_digits(&text, (uint64_t)(of_day / VJ_HOUR), 2);
    core_buf_put_char(&text, ':');
    put_digits(&text, (uint64_t)(of_day / VJ_MINUTE % VJ_MINUTE), 2);
    core_buf_put_char(&text, ':');
    put_digits(&text, (uint64_t)(of_day % VJ_MINUTE), 2);
    if (core_buf_overflow(&text)) return 0;
    out[text.len] = '\0';
    return text.len;
}

static bool two_digits(core_str_t text, size_t offset, int32_t *value) {
    char high = text.ptr[offset];
    char low = text.ptr[offset + 1u];
    if (high < '0' || high > '9' || low < '0' || low > '9') return false;
    *value = (high - '0') * TEN + (low - '0');
    return true;
}

bool vj_local_utc(core_str_t text, int64_t *utc) {
    int32_t day;
    int32_t hours;
    int32_t minutes;
    int32_t seconds;
    if (text.ptr == NULL || text.len != VJ_LOCAL_TEXT || text.ptr[DATE_BYTES] != 'T') return false;
    if (text.ptr[13] != ':' || text.ptr[16] != ':') return false;
    if (!eutime_day_from_text((core_str_t){text.ptr, DATE_BYTES}, &day)) return false;
    if (!two_digits(text, 11, &hours) || !two_digits(text, 14, &minutes) || !two_digits(text, 17, &seconds)) {
        return false;
    }
    *utc = eutime_local_to_utc(day, hours * VJ_HOUR + minutes * VJ_MINUTE + seconds, CLUB_UTC_OFFSET_S);
    return true;
}

size_t vj_uuid_text(uint32_t number, char out[VJ_UUID_TEXT + 1]) {
    core_buf_t text;
    if (!core_buf_init(&text, out, VJ_UUID_TEXT + 1)) return 0;
    core_buf_put_str(&text, core_str_from_cstr(k_uuid_head));
    put_digits(&text, number, UUID_TAIL_DIGITS);
    if (core_buf_overflow(&text)) return 0;
    out[text.len] = '\0';
    return text.len;
}

void vj_uuid_bytes(uint32_t number, uint8_t sale_id[CLUB_ID_BYTES]) {
    char text[VJ_UUID_TEXT + 1];
    size_t len = vj_uuid_text(number, text);
    memset(sale_id, 0, CLUB_ID_BYTES);
    if (len == 0 || !club_id_from_uuid_text(sale_id, text, len)) memset(sale_id, 0, CLUB_ID_BYTES);
}

void vj_money_text(int64_t cents, char *out, size_t cap) {
    core_buf_t text;
    uint64_t magnitude = cents < 0 ? (uint64_t)(-cents) : (uint64_t)cents;
    if (!core_buf_init(&text, out, cap - 1u)) return;
    if (cents < 0) core_buf_put_char(&text, '-');
    put_digits(&text, magnitude / 100u, 1);
    core_buf_put_char(&text, '.');
    put_digits(&text, magnitude % 100u, 2);
    out[core_buf_overflow(&text) ? 0 : text.len] = '\0';
}
