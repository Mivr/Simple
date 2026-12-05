#include <stdio.h>
#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/outside/viva/viva_request/tests/viva_request_model.h"

enum { OFFSET_S = 7200, DAY_S = 86400, HOUR_S = 3600, MINUTE_S = 60 };

static const int64_t latest = 7258032000;

static const char alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

bool model_local(int64_t utc, char out[MODEL_LOCAL_BYTES + 1]) {
    char day_text[16];
    int32_t day;
    int64_t second;
    if (utc <= 0 || utc >= latest) return false;
    day = eutime_local_day(utc, OFFSET_S);
    second = utc + eutime_offset_s(utc, OFFSET_S) - (int64_t)day * DAY_S;
    if (eutime_day_to_text(day, day_text, sizeof day_text) != 10) return false;
    day_text[10] = '\0';
    (void)snprintf(out, MODEL_LOCAL_BYTES + 1, "%sT%02d:%02d:%02d", day_text, (int)(second / HOUR_S),
                   (int)(second / MINUTE_S % 60), (int)(second % MINUTE_S));
    return strlen(out) == MODEL_LOCAL_BYTES;
}

bool model_zoned(int64_t utc, char out[MODEL_ZONED_BYTES + 1]) {
    char local[MODEL_LOCAL_BYTES + 1];
    int32_t offset;
    if (!model_local(utc, local)) return false;
    offset = eutime_offset_s(utc, OFFSET_S);
    (void)snprintf(out, MODEL_ZONED_BYTES + 1, "%s+%02d:%02d", local, (int)(offset / HOUR_S),
                   (int)(offset / MINUTE_S % 60));
    return strlen(out) == MODEL_ZONED_BYTES;
}

static void encode_three(const unsigned char *bytes, size_t present, char *out) {
    uint32_t bits = 0;
    for (size_t index = 0; index < 3; index++) bits = (bits << 8) | (index < present ? bytes[index] : 0u);
    for (size_t index = 0; index < 4; index++) {
        out[index] = index <= present ? alphabet[(bits >> (18u - 6u * index)) & 0x3Fu] : '=';
    }
}

void model_basic(const char *user, const char *password, char out[MODEL_TEXT_BYTES]) {
    static char pair[MODEL_TEXT_BYTES];
    size_t total;
    size_t written = 6;
    (void)snprintf(pair, sizeof pair, "%s:%s", user, password);
    total = strlen(pair);
    memcpy(out, "Basic ", written);
    for (size_t from = 0; from < total && written + 5 < MODEL_TEXT_BYTES; from += 3) {
        encode_three((const unsigned char *)pair + from, total - from < 3 ? total - from : 3, out + written);
        written += 4;
    }
    out[written] = '\0';
}
