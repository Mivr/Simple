#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/club/base/kit/kit.h"

enum { TEXT_BYTES = 36 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool ok) {
    if (!ok) {
        abort();
    }
}

static char lower(char c) {
    if (c >= 'A' && c <= 'F') return (char)(c - 'A' + 'a');
    return c;
}

static void require_same_text_ignoring_case(const char *got, const uint8_t *data) {
    size_t i;
    for (i = 0; i < TEXT_BYTES; i++) require(got[i] == lower((char)data[i]));
}

static void require_round_trip(const uint8_t id[CLUB_ID_BYTES], const uint8_t *data) {
    char text[TEXT_BYTES + 1];
    uint8_t back[CLUB_ID_BYTES];
    require(club_id_to_uuid_text(id, text, sizeof text) == TEXT_BYTES);
    require(text[TEXT_BYTES] == '\0');
    require_same_text_ignoring_case(text, data);
    require(club_id_from_uuid_text(back, text, TEXT_BYTES));
    require(memcmp(back, id, CLUB_ID_BYTES) == 0);
}

static void require_u32_form_consistent(const uint8_t id[CLUB_ID_BYTES]) {
    uint8_t again[CLUB_ID_BYTES];
    uint32_t n = 0;
    if (!club_id_to_u32(id, &n)) return;
    require(n != 0);
    club_id_from_u32(again, n);
    require(memcmp(again, id, CLUB_ID_BYTES) == 0);
}

static char upper(char c) {
    if (c >= 'a' && c <= 'f') return (char)(c - 'a' + 'A');
    return c;
}

static void require_bytes_survive_text(const uint8_t *data) {
    char text[TEXT_BYTES + 1];
    uint8_t back[CLUB_ID_BYTES];
    size_t i;
    require(club_id_to_uuid_text(data, text, sizeof text) == TEXT_BYTES);
    for (i = 0; i < TEXT_BYTES; i++) text[i] = upper(text[i]);
    require(club_id_from_uuid_text(back, text, TEXT_BYTES));
    require(memcmp(back, data, CLUB_ID_BYTES) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint8_t id[CLUB_ID_BYTES];
    uint8_t before[CLUB_ID_BYTES];
    if (size >= CLUB_ID_BYTES) require_bytes_survive_text(data);
    memset(id, 0x5A, sizeof id);
    memcpy(before, id, sizeof id);
    if (!club_id_from_uuid_text(id, (const char *)data, size)) {
        require(memcmp(id, before, sizeof id) == 0);
        return 0;
    }
    require(size == TEXT_BYTES);
    require_round_trip(id, data);
    require_u32_form_consistent(id);
    return 0;
}
