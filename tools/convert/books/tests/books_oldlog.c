#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/textparts/textparts.h"
#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/frame/convert.h"
#include "tools/convert/books/tests/books_oldlog.h"

enum { LOG_MAX = 1048576, RECORD_BYTES = 104, HEADER_BYTES = 32, HEADER_CRC_AT = 28 };

static unsigned char log_image[LOG_MAX];
static uint64_t log_size;
static uint64_t log_next_seq;

static void store(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) bytes[index] = (unsigned char)(value >> (8u * index));
}

void convert_books_kit_log_reset(void) {
    memset(log_image, 0, HEADER_BYTES);
    memcpy(log_image, "DLOG1", 5);
    store(log_image + 8, 1, 4);
    store(log_image + 12, RECORD_BYTES, 4);
    store(log_image + 16, 1, 8);
    store(log_image + HEADER_CRC_AT, rawfile_crc32c(log_image, HEADER_CRC_AT), 4);
    log_size = HEADER_BYTES;
    log_next_seq = 1;
}

const unsigned char *convert_books_kit_log_bytes(uint64_t *size) {
    *size = log_size;
    return log_image;
}

void convert_books_kit_log_raw(const kit_old *old) {
    unsigned char *record = log_image + log_size;
    if (log_size + RECORD_BYTES > sizeof log_image || old->bytes > CONVERT_OLD_PAYLOAD_BYTES) return;
    memset(record, 0, RECORD_BYTES);
    store(record, old->type, 2);
    record[2] = old->version;
    store(record + 4, old->corr, 4);
    store(record + 8, log_next_seq, 8);
    store(record + 16, log_next_seq * 3u, 8);
    if (old->bytes > 0) memcpy(record + 24, old->payload, old->bytes);
    store(record + 96, rawfile_crc32c(record, 96), 4);
    store(record + 100, log_next_seq, 4);
    log_size += RECORD_BYTES;
    log_next_seq++;
}

void convert_books_kit_log(uint16_t type, uint32_t corr, const void *payload, uint32_t bytes) {
    kit_old old = {type, KIT_VERSION, corr, payload, bytes};
    convert_books_kit_log_raw(&old);
}

uint32_t convert_books_kit_log_called(uint32_t person, int64_t now) {
    unsigned char payload[16];
    uint32_t corr = (uint32_t)log_next_seq;
    memset(payload, 0, sizeof payload);
    store(payload, person, 4);
    store(payload + 4, 2, 2);
    store(payload + 6, 1, 2);
    store(payload + 8, (uint64_t)now, 8);
    convert_books_kit_log(CONVERT_OLD_CALLED, corr, payload, sizeof payload);
    return corr;
}

uint32_t convert_books_kit_log_text(const kit_text *text) {
    core_str_t whole = {text->text, strlen(text->text)};
    uint32_t count = (uint32_t)textparts_count(whole);
    uint32_t logged = 0;
    for (uint32_t index = 0; index < count && index < text->parts; index++) {
        textparts_part_t part;
        if (!textparts_make(whole, index, &part)) return logged;
        store(part.owner, text->owner, 4);
        part.field = text->field;
        convert_books_kit_log(text->type, text->corr, &part, sizeof part);
        logged++;
    }
    return logged;
}
