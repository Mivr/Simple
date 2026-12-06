#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/httproute/httproute.h"

enum {
    ROWS_MAX = HTTPROUTE_ROWS_MAX + 2,
    PIECES_MAX = ROWS_MAX + 3,
    ANSWER_ROOM = 256,
    HEAD_BYTES = 3,
    SEED_COUNT = 18,
    BODY_MAX = 4096,
    JSON_ROOM = BODY_MAX + ANSWER_ROOM,
    FAR_PAST = 200
};

static const char *const seeds[SEED_COUNT] = {
    "\x01\x95\x01POST\n/mcp\nhttps://client.example\n/mcp\nhttps://client.example",
    "\x01\x95\x01post\n/mcp\n\n/mcp",
    "\x01\x95\x01PATCH\n/mcp/\nhttps://client.example:443\n/mcp\nhttps://client.example",
    "\x03\x94\x01GET\n/MCP\nHTTPS://CLIENT.EXAMPLE\n/mcp\nhttps://client.example",
    "\x7f\x93\001DELETE\n/%6dcp\nhttps://client.exampl\n/mcp\n/other",
    "\xff\xf4\x01TRACE\n\nnull\n/mcp\n/status\n/mcp",
    "\x80\xb2\x04OPTIONS\n/mcp?x=1\nhttps://client.example.evil\n/mcp",
    "\x16\x95\x01PUT\n/status\nhttps://other.example\n/mcp\n/status\nhttps://other.example",
    "\x01\x93\x01POST\n/mcp",
    "\x01\x95\x01POST",
    "\x02\x01\x01",
    "\x01\xcc\x04HEAD\n//mcp\n\n\n\n\n\n\n\n\n\n\n",
    "\x60\x2b\x01M-SEARCH\n/mcp#x\n \n/a\n/b\n/c\n/d\n/e\n/f\n/g\n/h",
    "\x01\xf7\x01POSTX\n/mcp\nhttps://client.example\n/mcp\nhttps://client.example\nhttps://client.example",
    "\x01\xb0\x04POST\n/h\n/h\n/a\n/b\n/c\n/d\n/e\n/f\n/g\n/h",
    "\x01\xb0\x04POST\n/a\n/a\n/a\n/b\n/c\n/d\n/e\n/f\n/g\n/h\n/i",
    "\x01\xb0\x04POST\n/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n{}\n"
    "/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa",
    "\x01\xe8\x03POST\n/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":{}}\n"
    "/aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n/mcp",
};

typedef struct fuzz_input {
    core_str_t piece[PIECES_MAX];
    uint8_t count;
    uint8_t verbs;
    uint16_t status;
} fuzz_input;

static bool seeded;
static httproute_row row_space[ROWS_MAX];
static fuzz_input current_input;
static char json_bytes[JSON_ROOM];
static char json_again[JSON_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool same(core_str_t left, core_str_t right) {
    return left.len == right.len && (left.len == 0 || memcmp(left.ptr, right.ptr, left.len) == 0);
}

static void split(const char *bytes, size_t size, fuzz_input *input) {
    size_t start = 0;
    input->count = 0;
    while (start <= size && input->count < PIECES_MAX) {
        const char *line = size > start ? memchr(bytes + start, '\n', size - start) : NULL;
        size_t end = line == NULL ? size : (size_t)(line - bytes);
        input->piece[input->count++] = (core_str_t){bytes + start, end - start};
        start = end + 1u;
    }
}

static void check_origin(const fuzz_input *input) {
    uint8_t listed = input->count > 3 ? (uint8_t)(input->count - 3) : 0;
    core_str_t origin = input->count > 2 ? input->piece[2] : (core_str_t){NULL, 0};
    bool want = input->count <= 2;
    const core_str_t *list = input->count > 3 ? &input->piece[3] : NULL;
    for (uint8_t index = 0; index < listed && !want; index++) {
        want = same(origin, input->piece[3 + index]);
    }
    require(httproute_origin(list, listed, origin) == (want && listed <= HTTPROUTE_ORIGINS_MAX));
    require(!httproute_origin(list, (uint8_t)(listed + FAR_PAST), origin));
}

static void fill_rows(const fuzz_input *input, httproute_row *rows, httproute_table *table) {
    table->rows = rows;
    table->count = input->count > 3 ? (uint16_t)(input->count - 3) : 0;
    for (uint16_t index = 0; index < table->count; index++) {
        rows[index] = (httproute_row){input->piece[3 + index], (uint8_t)(input->verbs << index | input->verbs >> (8 - index % 8) % 8), 1, {0}};
    }
}

static bool held(core_str_t row_path, core_str_t path) {
    return row_path.len > 0 && row_path.len <= HTTPROUTE_PATH_MAX && same(row_path, path);
}

static uint16_t first_holder(const httproute_table *table, core_str_t path) {
    if (table->count > HTTPROUTE_ROWS_MAX) {
        return UINT16_MAX;
    }
    for (uint16_t index = 0; index < table->count; index++) {
        if (held(table->rows[index].path, path)) {
            return index;
        }
    }
    return UINT16_MAX;
}

static void check_match(const fuzz_input *input) {
    httproute_table table;
    uint16_t row = 0;
    core_str_t path = input->count > 1 ? input->piece[1] : (core_str_t){NULL, 0};
    uint8_t verb = httproute_verb_of(input->piece[0]);
    fill_rows(input, row_space, &table);
    httproute_rc decision = httproute_match(&table, path, verb, &row);
    require(verb >= HTTPROUTE_POST && verb <= HTTPROUTE_OTHER && row == first_holder(&table, path));
    if (decision == HTTPROUTE_NO_PATH) {
        require(row == UINT16_MAX);
        return;
    }
    bool takes = verb < HTTPROUTE_OTHER && (row_space[row].verbs >> (verb - 1) & 1u) != 0;
    require(row < table.count && (decision == HTTPROUTE_SERVE) == takes && (takes || decision == HTTPROUTE_NO_VERB));
}

static void check_far_past(const fuzz_input *input) {
    httproute_table table;
    uint16_t row = 0;
    core_str_t path = input->count > 1 ? input->piece[1] : (core_str_t){NULL, 0};
    fill_rows(input, row_space, &table);
    table.count = (uint16_t)(UINT16_MAX - input->status);
    require(httproute_match(&table, path, HTTPROUTE_POST, &row) == HTTPROUTE_NO_PATH && row == UINT16_MAX);
}

static void check_bare(core_str_t answer, uint8_t verbs) {
    static const char tail[] = "\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
    bool has_allow = core_str_find(answer, core_str_from_cstr("\r\nAllow: ")) != CORE_NPOS;
    require(core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 ")) && answer.len >= 9 + sizeof tail);
    core_str_t end = {answer.ptr + answer.len - (sizeof tail - 1u), sizeof tail - 1u};
    require(same(end, core_str_from_cstr(tail)) && has_allow == ((verbs & 0x7Fu) != 0));
}

static void check_write(const fuzz_input *input, size_t room) {
    char bytes[ANSWER_ROOM];
    core_buf_t answer;
    require(core_buf_init(&answer, bytes, room));
    if (!httproute_write_bare(input->status, input->verbs, &answer)) {
        require(core_buf_len(&answer) == 0);
        return;
    }
    check_bare(core_buf_str(&answer), input->verbs);
}

static bool writable(uint16_t status) {
    return status >= 200 && status <= 599 && status != 204 && status != 304;
}

static void check_json_bytes(core_str_t answer, core_str_t body) {
    static const char middle[] = "\r\nContent-Type: application/json\r\nContent-Length: ";
    static const char close_tail[] = "\r\nConnection: close\r\n\r\n";
    size_t at_type = core_str_find(answer, core_str_from_cstr(middle));
    size_t at_close = core_str_find(answer, core_str_from_cstr(close_tail));
    require(core_str_starts_with(answer, core_str_from_cstr("HTTP/1.1 ")) && at_type != CORE_NPOS && at_close != CORE_NPOS);
    require(at_close + sizeof close_tail - 1u + body.len == answer.len);
    require(body.len == 0 || memcmp(answer.ptr + answer.len - body.len, body.ptr, body.len) == 0);
}

static size_t json_written(uint16_t status, core_str_t body, char *bytes, size_t room) {
    core_buf_t answer;
    require(core_buf_init(&answer, bytes, room));
    if (!httproute_write_json(status, body, &answer)) {
        require(core_buf_len(&answer) == 0);
        return 0;
    }
    return core_buf_len(&answer);
}

static void check_json(const uint8_t *data, size_t size, uint16_t status) {
    core_str_t body = {(const char *)data, size < BODY_MAX ? size : BODY_MAX};
    size_t need = json_written(status, body, json_bytes, sizeof json_bytes);
    require((need > 0) == writable(status));
    if (need == 0) {
        return;
    }
    check_json_bytes((core_str_t){json_bytes, need}, body);
    require(json_written(status, body, json_again, need) == 0);
    require(json_written(status, body, json_again, need + 1u) == need && memcmp(json_bytes, json_again, need) == 0);
}

static void run_one(const uint8_t *data, size_t size) {
    if (size < HEAD_BYTES) {
        return;
    }
    current_input.verbs = data[0];
    current_input.status = (uint16_t)((data[1] | data[2] << 8) % 1000);
    split((const char *)data + HEAD_BYTES, size - HEAD_BYTES, &current_input);
    check_origin(&current_input);
    check_match(&current_input);
    check_far_past(&current_input);
    check_json(data + HEAD_BYTES, size - HEAD_BYTES, current_input.status);
    check_write(&current_input, ANSWER_ROOM);
    check_write(&current_input, data[1] % ANSWER_ROOM);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (!seeded) {
        for (size_t index = 0; index < SEED_COUNT; index++) {
            run_one((const uint8_t *)seeds[index], strlen(seeds[index]));
        }
        seeded = true;
    }
    run_one(data, size);
    return 0;
}
