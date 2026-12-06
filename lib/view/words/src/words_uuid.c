#include "lib/view/words/words.h"

#include <stdbool.h>

static const char words_hex[] = "0123456789abcdef";

static bool words_dashed_before(size_t index) {
    return index == 4 || index == 6 || index == 8 || index == 10;
}

size_t words_uuid_text(const uint8_t identity[WORDS_IDENTITY_BYTES], char *place, size_t capacity) {
    size_t length = 0;
    if (identity == NULL || place == NULL || capacity < WORDS_UUID_BYTES) return 0;
    for (size_t index = 0; index < WORDS_IDENTITY_BYTES; index++) {
        if (words_dashed_before(index)) place[length++] = '-';
        place[length++] = words_hex[identity[index] >> 4];
        place[length++] = words_hex[identity[index] & 15u];
    }
    return length;
}

void words_put_uuid(rows *builder, uint8_t key, const uint8_t identity[WORDS_IDENTITY_BYTES]) {
    char shown[WORDS_UUID_BYTES];
    rows_text(builder, key, (core_str_t){shown, words_uuid_text(identity, shown, sizeof shown)});
}
