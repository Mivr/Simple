#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"

enum { COMMANDS = 6, NAMES = 4, TEMPLATE_ROOM = 8192 };

static const char *const g_names[NAMES] = {"A", "B", "ses", "MISSING"};
static const credfx_secret g_secrets[] = {{"A", "SecretValueA", "host.example", false},
                                          {"B", "0123456789abcdef", "host.example", false},
                                          {"ses", "TakenValue", "host.example", true}};
static const credfx_store g_store = {g_secrets, 3, "host.example"};
static char g_template_room[TEMPLATE_ROOM];
static credfx_filled g_filled;

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t offset;
} input_reader;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static uint8_t next_byte(input_reader *reader) {
    return reader->offset < reader->size ? reader->data[reader->offset++] : 0;
}

static core_str_t next_text(input_reader *reader) {
    size_t wanted = next_byte(reader) % 24;
    size_t left = reader->size - reader->offset;
    core_str_t text = {(const char *)reader->data + reader->offset, wanted < left ? wanted : left};
    reader->offset += text.len;
    return text;
}

static void command(cred_writer *writer, input_reader *reader) {
    uint8_t choice = next_byte(reader);
    switch (choice % COMMANDS) {
    case 0:
        cred_put_literal(writer, next_text(reader));
        break;
    case 1:
        cred_put_name(writer, (choice & 0x10) != 0 ? CRED_TAKEN : CRED_SECRET, credfx_view(g_names[(choice >> 5) % NAMES]));
        break;
    case 2:
        cred_open(writer, (uint8_t)(choice >> 4), (uint16_t)(choice >> 4 == CRED_TRUNCATE ? next_byte(reader) : 0));
        break;
    case 3:
        cred_close(writer);
        break;
    case 4:
        cred_put_name(writer, (uint8_t)(choice >> 4), next_text(reader));
        break;
    default:
        cred_open(writer, CRED_GROUP, 0);
        break;
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t out;
    cred_writer writer;
    input_reader reader = {data, size, 0};
    cred_rc verdict;
    require(core_buf_init(&out, g_template_room, sizeof g_template_room));
    memset(&writer, 0, sizeof writer);
    writer.out = &out;
    while (reader.offset < reader.size) {
        command(&writer, &reader);
    }
    if (core_buf_overflow(&out) || writer.depth != 0) {
        return 0;
    }
    require(cred_check(core_buf_str(&out)) == CRED_OK);
    verdict = credfx_fill(&g_filled, core_buf_str(&out), &g_store);
    require(verdict != CRED_TWICE && verdict != CRED_NOT_FOUND);
    require(credfx_zero_after(g_filled.storage, core_buf_len(&g_filled.buf), sizeof g_filled.storage));
    return 0;
}
