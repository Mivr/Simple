#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/venue/tests/venue_parity.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { SHAPE_IDS, SHAPE_TIPS, SHAPE_DAY, SHAPE_BRAND };

enum { EDGE_PICKS = 40, SMALL_IDS = 20, LIST_MOST = 20, REPEAT_EVERY = 8, DECIMAL = 10 };

enum { VALUE_ROOM = 160, VALUES = 8, UUID_BYTES = 16, UUID_TEXT = 36, PRINTABLE_SPAN = 94, TEXT_SPAN = 95 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t offset;
} fuzz_reader;

static char rooms[VALUES][VALUE_ROOM];
static core_str_t values[VALUES];

static uint8_t next(fuzz_reader *reader) { return reader->offset < reader->size ? reader->data[reader->offset++] : 0; }

static void put(char *room, size_t *used, char byte) {
    if (*used < VALUE_ROOM) room[(*used)++] = byte;
}

static char id_char(uint8_t byte) {
    if (byte < 170) return (char)('0' + byte % 10);
    if (byte < 215) return ',';
    return (char)byte;
}

static char tip_char(uint8_t byte) {
    if (byte < 190) return (char)('!' + byte % PRINTABLE_SPAN);
    if (byte < 225) return ',';
    return (char)byte;
}

static void id_part(fuzz_reader *reader, char *room, size_t *used, size_t position) {
    static const char *const edges[] = {"4294967295", "4294967296", "18446744073709551617", "99999999999", "0", "07", "", "1"};
    uint8_t pick = next(reader);
    size_t value = pick % REPEAT_EVERY == 0 ? pick % SMALL_IDS + 1u : position + 1u;
    if (pick < EDGE_PICKS) {
        const char *text = edges[pick % (sizeof edges / sizeof edges[0])];
        for (size_t index = 0; text[index] != '\0'; index++) put(room, used, text[index]);
        return;
    }
    if (value >= DECIMAL) put(room, used, (char)('0' + value / DECIMAL));
    put(room, used, (char)('0' + value % DECIMAL));
}

static size_t id_list(fuzz_reader *reader, char *room) {
    size_t count = next(reader) % LIST_MOST;
    size_t used = 0;
    for (size_t index = 0; index < count; index++) {
        if (index > 0) put(room, &used, ',');
        id_part(reader, room, &used, index);
    }
    return used;
}

static size_t list_text(fuzz_reader *reader, char *room, bool tips) {
    size_t length = next(reader) % 48u;
    size_t used = 0;
    if (!tips && length % 2u == 0) return id_list(reader, room);
    for (size_t index = 0; index < length; index++) put(room, &used, tips ? tip_char(next(reader)) : id_char(next(reader)));
    return used;
}

static void uuid_text(fuzz_reader *reader, char *room, size_t *used) {
    static const char hex[] = "0123456789abcdef";
    static const bool dash_before[UUID_BYTES] = {[4] = true, [6] = true, [8] = true, [10] = true};
    uint8_t control = next(reader);
    size_t start = *used;
    for (size_t index = 0; index < UUID_BYTES; index++) {
        uint8_t byte = next(reader);
        if (dash_before[index]) put(room, used, '-');
        put(room, used, hex[byte >> 4]);
        put(room, used, hex[byte & 15u]);
    }
    if (control % 4u == 0 && *used >= start + UUID_TEXT) room[start + next(reader) % UUID_TEXT] = (char)next(reader);
}

static void url_text(fuzz_reader *reader, char *room, size_t *used) {
    size_t length = next(reader) % 44u;
    for (size_t index = 0; index < length; index++) {
        uint8_t byte = next(reader);
        put(room, used, byte < 240 ? (char)('!' + byte % PRINTABLE_SPAN) : (char)byte);
    }
}

static void name_text(fuzz_reader *reader, char *room, size_t *used) {
    static const uint8_t edge_bytes[] = {0x1f, 0x20, 0x7e, 0x7f, 0x80, 0xff, 0x00, 0x09};
    size_t length = next(reader) % 32u;
    for (size_t index = 0; index < length; index++) {
        uint8_t byte = next(reader);
        if (byte < 150) put(room, used, (char)(' ' + byte % TEXT_SPAN));
        else if (byte < 220) put(room, used, (char)0xd0);
        if (byte >= 150 && byte < 220) put(room, used, (char)(0x90 + byte % 16u));
        if (byte >= 220) put(room, used, (char)edge_bytes[byte % sizeof edge_bytes]);
    }
}

static size_t brand_text(fuzz_reader *reader, char *room) {
    size_t used = 0;
    uint8_t joins = next(reader);
    uuid_text(reader, room, &used);
    put(room, &used, joins % 8u == 0 ? (char)next(reader) : ' ');
    url_text(reader, room, &used);
    if (joins % 16u != 1u) put(room, &used, ' ');
    name_text(reader, room, &used);
    if (joins % 32u == 3u) used = used < UUID_TEXT + 2u ? used : next(reader) % (UUID_TEXT + 2u);
    return used;
}

static size_t day_text(fuzz_reader *reader, char *room) {
    static const char *const days[] = {"2025-01-01", "2024-02-29", "2025-02-30", "1970-01-01", "2025-1-01"};
    uint8_t choice = next(reader);
    size_t used = 0;
    if (choice < 200) {
        const char *day = days[choice % (sizeof days / sizeof days[0])];
        memcpy(room, day, strlen(day));
        return strlen(day);
    }
    for (size_t index = 0; index < 10; index++) put(room, &used, next(reader) % 2u == 0 ? '-' : id_char(next(reader)));
    return used;
}

static size_t shaped(fuzz_reader *reader, char *room, uint8_t shape) {
    if (shape == SHAPE_BRAND) return brand_text(reader, room);
    if (shape == SHAPE_DAY) return day_text(reader, room);
    return list_text(reader, room, shape == SHAPE_TIPS);
}

static void fill_one(fuzz_reader *reader, size_t index, uint8_t shape) {
    uint8_t kind = next(reader) % 8u;
    size_t length = 0;
    values[index] = (core_str_t){NULL, 0};
    if (kind == 0) return;
    if (kind == 2 && index > 0) {
        memcpy(rooms[index], rooms[index - 1u], VALUE_ROOM);
        length = values[index - 1u].len;
    } else if (kind != 1) {
        length = shaped(reader, rooms[index], shape);
    }
    values[index] = (core_str_t){rooms[index], length};
}

static venue_parity_verdict one_case(fuzz_reader *reader, uint8_t parser) {
    if (parser == 0) {
        for (size_t index = 0; index < CLUB_VENUE_ICASH_KEYS - 1u; index++) fill_one(reader, index, SHAPE_IDS);
        fill_one(reader, CLUB_VENUE_ICASH_KEYS - 1u, SHAPE_TIPS);
        return venue_parity_tills(values);
    }
    if (parser == 1) {
        fill_one(reader, 0, SHAPE_IDS);
        fill_one(reader, 1, SHAPE_DAY);
        return venue_parity_viva(values[0], values[1]);
    }
    for (size_t index = 0; index < CLUB_VENUE_BRAND_KEYS; index++) fill_one(reader, index, SHAPE_BRAND);
    return venue_parity_brands(values);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {data, size, 0};
    if (size == 0) return 0;
    if (one_case(&reader, (uint8_t)(next(&reader) % 3u)) == PARITY_DIFFERENT) abort();
    return 0;
}
