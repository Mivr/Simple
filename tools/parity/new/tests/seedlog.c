#include <string.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/venue/old/old_people.h"
#include "tools/parity/new/tests/seedlog.h"

enum {
    OLD_HEADER = 32,
    OLD_RECORD = 104,
    OLD_EVENT = 96,
    OLD_CRC_AT = 28,
    OLD_PAYLOAD_AT = 24,
    OLD_TEXT_AT = 8,
    OLD_PAYLOAD_BYTES = 72,
    OLD_CALLED = 0x0F40,
    OLD_CALLED_BYTES = 16,
    OLD_LOG_BYTES = 65536
};

static unsigned char old_log[OLD_LOG_BYTES];
static size_t old_size;
static uint64_t old_seq;

static void store_le(unsigned char *bytes, uint64_t value, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        bytes[index] = (unsigned char)(value >> (8u * index));
    }
}

void seedlog_start(void) {
    memset(old_log, 0, sizeof old_log);
    memcpy(old_log, "DLOG1", 5);
    store_le(old_log + 8, 1, 4);
    store_le(old_log + 12, OLD_RECORD, 4);
    store_le(old_log + 16, 1, 8);
    store_le(old_log + OLD_CRC_AT, rawfile_crc32c(old_log, OLD_CRC_AT), 4);
    old_size = OLD_HEADER;
    old_seq = 1;
}

void seedlog_record(uint16_t type, uint32_t corr, const void *payload, size_t bytes) {
    unsigned char *record = old_log + old_size;
    if (old_size + OLD_RECORD > sizeof old_log || bytes > OLD_PAYLOAD_BYTES) {
        return;
    }
    memset(record, 0, OLD_RECORD);
    store_le(record, type, 2);
    record[2] = OLD_PEOPLE_VERSION;
    store_le(record + 4, corr, 4);
    store_le(record + 8, old_seq, 8);
    store_le(record + 16, old_seq * 5u, 8);
    if (bytes > 0) {
        memcpy(record + OLD_PAYLOAD_AT, payload, bytes);
    }
    store_le(record + OLD_EVENT, rawfile_crc32c(record, OLD_EVENT), 4);
    store_le(record + OLD_EVENT + 4, old_seq, 4);
    old_size += OLD_RECORD;
    old_seq++;
}

void seedlog_text_in(uint16_t type, uint32_t corr, uint32_t person, const char *text) {
    unsigned char payload[OLD_PAYLOAD_BYTES];
    size_t length = strlen(text);
    if (length > OLD_PEOPLE_TEXT_BYTES) {
        return;
    }
    memset(payload, 0, sizeof payload);
    store_le(payload, person, 4);
    memcpy(payload + OLD_TEXT_AT, text, length);
    seedlog_record(type, corr, payload, sizeof payload);
}

void seedlog_text(uint16_t type, uint32_t person, const char *text) {
    seedlog_text_in(type, 0, person, text);
}

uint32_t seedlog_called(uint32_t person, int64_t now) {
    unsigned char payload[OLD_CALLED_BYTES];
    uint32_t corr = (uint32_t)old_seq;
    memset(payload, 0, sizeof payload);
    store_le(payload, person, 4);
    store_le(payload + 4, 2, 2);
    store_le(payload + 6, 1, 2);
    store_le(payload + 8, (uint64_t)now, 8);
    seedlog_record(OLD_CALLED, corr, payload, sizeof payload);
    return corr;
}

void seedlog_notify(void) {
    static const char raised[] = "Unmatched money 2025-05";
    seedlog_record(SEEDLOG_NOTIFY, 0, raised, sizeof raised - 1u);
}

void seedlog_people(void) {
    seedlog_start();
    seedlog_text(OLD_PEOPLE_ADDED, 1, "Seed One");
    seedlog_text(OLD_PEOPLE_EMAIL_SET, 1, "caller01@example.org");
    seedlog_text(OLD_PEOPLE_ADDED, 2, "Seed Two");
    seedlog_text(OLD_PEOPLE_EMAIL_SET, 2, "two@example.org");
}

void seedlog_damage(uint32_t record) {
    size_t place = OLD_HEADER + (size_t)record * OLD_RECORD + OLD_PAYLOAD_AT;
    if (place < old_size) {
        old_log[place] ^= 1u;
    }
}

core_str_t seedlog_bytes(void) {
    return (core_str_t){(const char *)old_log, old_size};
}
