#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/mod/http/tests/http_bench.h"
#include "lib/mod/http/tests/http_direct.h"
#include "lib/mod/http/tests/http_model.h"
#include "lib/rt/evcat/evcat.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_TAIL_ROOM = 2048, FUZZ_PATHS = 6, FUZZ_JOURNAL_LIMIT = 4194304, FUZZ_KIT_ONE_IN = 16 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t position;
} reader;

typedef struct record {
    bool received;
    bool stored;
    bool stepped;
    int64_t time_us;
    uint32_t tail_bytes;
    http_received receipt;
    http_refused refusal;
} record;

static const char *const fuzz_paths[FUZZ_PATHS] = {"/mcp", "/status", "/other", "/mcp/", "/", "/register"};
static const int64_t fuzz_times[] = {INT64_MIN, INT64_MIN + 1, -1, 0, 1, 1764965000000000, INT64_MAX};
static const uint16_t fuzz_statuses[] = {0, 199, 200, 204, 299, 304, 400, 403, 404, 405, 411, 413, 431,
                                         500, 501, 503, 505, 599, 600, UINT16_MAX};

enum { FUZZ_OWES_NOTHING = 0, FUZZ_OWES_THE_ENDPOINT = 1, FUZZ_OWES_A_FAMILY = 2, FUZZ_FRONTS = 3 };

static const declare_endpoint fuzz_endpoints[] = {{.path = "/mcp", .verbs = 1, .serve = 1}};
static const declare_family fuzz_families[] = {{.name = "lamps", .title = "Lamps", .summary = "Lamps.", .order = 0}};
static const declare_table fuzz_fronts[FUZZ_FRONTS] = {
    {0},
    {.endpoints = fuzz_endpoints, .endpoint_count = 1},
    {.endpoints = fuzz_endpoints, .families = fuzz_families, .endpoint_count = 1, .family_count = 1},
};

static _Alignas(8) unsigned char fuzz_tail[FUZZ_TAIL_ROOM];
static unsigned char fuzz_edge[FUZZ_TAIL_ROOM];
static _Alignas(8) unsigned char fuzz_payload[HTTP_RECEIVED_BYTES + FUZZ_TAIL_ROOM];
static char fuzz_expected[HTTP_MODEL_ROOM];
static http_direct_book fuzz_book;
static bool fuzz_open;
static uint8_t fuzz_front;

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t take_byte(reader *input) {
    if (input->position >= input->size) return 0;
    return input->data[input->position++];
}

static uint64_t take_value(reader *input, unsigned bytes) {
    uint64_t value = 0;
    for (unsigned index = 0; index < bytes; index++) value |= (uint64_t)take_byte(input) << (8u * index);
    return value;
}

static void take_bytes(reader *input, unsigned char *bytes, uint32_t length) {
    for (uint32_t index = 0; index < length; index++) bytes[index] = take_byte(input);
}

static void ensure_open(void) {
    if (fuzz_open && http_bench_kit()->journal_used < FUZZ_JOURNAL_LIMIT) return;
    require(http_bench_open());
    fuzz_open = true;
}

static void fill_row(reader *input, endpoints_endpoint *row) {
    uint8_t shape = take_byte(input);
    const char *path = fuzz_paths[shape % FUZZ_PATHS];
    memset(row, 0, sizeof *row);
    row->path_bytes = (uint8_t)strlen(path);
    memcpy(row->path, path, row->path_bytes);
    if (shape % 7u == 0u) row->path_bytes = (uint8_t)(64u + take_byte(input) % 3u);
    if (shape % 11u == 0u) take_bytes(input, (unsigned char *)row->path, ENDPOINTS_PATH_MAX);
    if (shape % 13u == 0u) row->path_bytes = take_byte(input);
    row->verbs = shape % 5u == 0u ? take_byte(input) : (uint8_t)(1u << (take_byte(input) % 8u));
    row->accepted = shape % 9u == 0u ? take_byte(input) % 2u : 1u;
    row->serve = take_byte(input);
}

static void declare_the_endpoint(endpoints_state *scene) {
    endpoints_endpoint *first = &scene->rows.endpoints[0];
    memset(first, 0, sizeof *first);
    memcpy(first->path, "/mcp", 4);
    first->path_bytes = 4;
    first->verbs = 1;
    first->serve = 1;
    first->accepted = 1;
    if (scene->rows.endpoint_count == 0u) scene->rows.endpoint_count = 1;
}

static void build_table(reader *input) {
    endpoints_state *scene = http_bench_scene();
    uint8_t shape = take_byte(input);
    uint8_t count = (uint8_t)(shape % 10u);
    if (shape >= 240u) count = take_byte(input);
    memset(&scene->rows, 0, sizeof scene->rows);
    scene->own.system = (uint16_t)take_value(input, 2);
    scene->own.slot = (uint16_t)take_value(input, 2);
    scene->rows.endpoint_count = count;
    for (uint32_t index = 0; index < ENDPOINTS_ROWS_MAX; index++) fill_row(input, &scene->rows.endpoints[index]);
    fuzz_front = (uint8_t)(take_byte(input) % FUZZ_FRONTS);
    if (shape % 3u == 0u && fuzz_front == FUZZ_OWES_THE_ENDPOINT) declare_the_endpoint(scene);
}

static bool model_complete(const endpoints_rows *rows) {
    const endpoints_endpoint *first = NULL;
    if (rows == NULL) return false;
    if (fuzz_front == FUZZ_OWES_NOTHING) return true;
    if (fuzz_front == FUZZ_OWES_A_FAMILY || rows->endpoint_count == 0u) return false;
    first = &rows->endpoints[0];
    if (first->accepted != 1u || first->verbs != 1u || first->serve != 1u || first->path_bytes != 4u) return false;
    return memcmp(first->path, "/mcp", 4) == 0;
}

static uint32_t pick_path(reader *input, unsigned char *tail) {
    uint8_t shape = take_byte(input);
    const char *path = fuzz_paths[shape % FUZZ_PATHS];
    uint32_t length = (uint32_t)strlen(path);
    memcpy(tail, path, length);
    if (shape % 8u == 7u) {
        length = take_byte(input) % 80u;
        take_bytes(input, tail, length);
    }
    if (shape >= 250u) length = 256u + take_byte(input);
    return length;
}

static int64_t pick_time(reader *input) {
    uint8_t shape = take_byte(input);
    if (shape % 4u == 0u) return fuzz_times[(shape / 4u) % (sizeof fuzz_times / sizeof fuzz_times[0])];
    return (int64_t)take_value(input, 8);
}

static uint8_t pick_verb(reader *input) {
    uint8_t shape = take_byte(input);
    return shape < 200u ? (uint8_t)(shape % 9u) : take_byte(input);
}

static uint32_t fill_parts(reader *input, uint16_t *parts, uint32_t count, uint32_t place) {
    for (uint32_t index = 0; index < count; index++) {
        uint32_t length = take_byte(input) % 24u;
        if (place + length > FUZZ_TAIL_ROOM) length = 0;
        parts[index] = (uint16_t)length;
        take_bytes(input, fuzz_tail + place, length);
        place += length;
    }
    return place;
}

static void build_received(reader *input, record *built, uint32_t path_bytes) {
    http_received *event = &built->receipt;
    uint16_t parts[6];
    memset(event, 0, sizeof *event);
    event->conn = take_value(input, 8);
    event->check.verdict = take_byte(input) % 20u;
    event->headers = take_byte(input) % 9u;
    event->verb = pick_verb(input);
    event->path_bytes = (uint16_t)path_bytes;
    built->tail_bytes = fill_parts(input, parts, 6, path_bytes);
    event->kid_bytes = parts[0];
    event->email_bytes = parts[1];
    event->claim_bytes = parts[2];
    event->version_bytes = parts[3];
    event->method_bytes = parts[4];
    event->name_bytes = parts[5];
}

static void build_refused(reader *input, record *built, uint32_t path_bytes) {
    http_refused *event = &built->refusal;
    uint16_t kid[1];
    uint8_t shape = take_byte(input);
    memset(event, 0, sizeof *event);
    event->conn = take_value(input, 8);
    event->reason = shape < 224u ? (uint8_t)(shape % 7u) : take_byte(input);
    event->status = (shape & 1u) == 0u ? fuzz_statuses[take_byte(input) % 20u] : (uint16_t)take_value(input, 2);
    event->verb = pick_verb(input);
    event->path_bytes = (uint16_t)path_bytes;
    event->head_bytes = (uint32_t)take_value(input, 4);
    built->tail_bytes = fill_parts(input, kid, 1, path_bytes);
    event->kid_bytes = (uint8_t)kid[0];
}

static record build_record(reader *input) {
    record built;
    uint8_t shape = take_byte(input);
    uint32_t path_bytes = pick_path(input, fuzz_tail);
    memset(&built, 0, sizeof built);
    built.received = (shape & 1u) != 0u;
    built.stored = (shape & 2u) != 0u;
    built.stepped = (shape & 4u) != 0u;
    built.time_us = pick_time(input);
    if (path_bytes > 256u) memset(fuzz_tail, 'p', path_bytes);
    if (built.received) build_received(input, &built, path_bytes);
    if (!built.received) build_refused(input, &built, path_bytes);
    if ((shape & 0x18u) == 0x18u) built.tail_bytes = built.tail_bytes > 0 ? built.tail_bytes - 1u : 1u;
    return built;
}

static uint32_t payload_of(const record *built) {
    uint32_t fixed = built->received ? HTTP_RECEIVED_BYTES : HTTP_REFUSED_BYTES;
    if (built->received) memcpy(fuzz_payload, &built->receipt, fixed);
    if (!built->received) memcpy(fuzz_payload, &built->refusal, fixed);
    memcpy(fuzz_payload + fixed, fuzz_tail, built->tail_bytes);
    return fixed + built->tail_bytes;
}

static evtest_rc expected_result(const record *built, uint32_t length) {
    const ev_entry *entry = built->received ? &http_received_entry : &http_refused_entry;
    if (evcat_layout(entry, fuzz_payload, length) != EVCAT_VALID) return EVTEST_INVALID;
    if (!built->stored && evcat_values(entry, fuzz_payload, length) != EVCAT_VALID) return EVTEST_INVALID;
    return EVTEST_OK;
}

static http_model_answer model_of(const record *built, const endpoints_rows *rows, const unsigned char *tail) {
    http_model_scene scene = {.rows = rows, .tail = tail, .tail_bytes = built->tail_bytes, .time_us = built->time_us,
                              .complete = model_complete(rows)};
    if (built->received) return http_model_received(&scene, &built->receipt);
    return http_model_refused(&scene, &built->refusal);
}

static uint64_t conn_of(const record *built) {
    return built->received ? built->receipt.conn : built->refusal.conn;
}

static void check_kit_output(const record *built) {
    http_model_answer answer = model_of(built, &http_bench_scene()->rows, fuzz_tail);
    uint32_t length;
    if (!answer.answers) {
        require(http_bench_silent());
        return;
    }
    length = http_model_bytes(answer, fuzz_expected);
    require(length < HTTP_MODEL_ROOM);
    fuzz_expected[length] = '\0';
    require(http_bench_answers(conn_of(built), fuzz_expected));
}

static void deliver(const record *built) {
    uint32_t length = payload_of(built);
    evtest_event event = {.kind = built->received ? HTTP_BENCH_RECEIVED_KIND : HTTP_BENCH_REFUSED_KIND,
                          .len = length, .payload = fuzz_payload, .time_us = built->time_us, .stored = built->stored};
    evtest_rc expected = expected_result(built, length);
    evtest_rc result = built->stepped ? evtest_kit_step(http_bench_kit(), &event)
                                      : evtest_kit_deliver(http_bench_kit(), &event);
    require(result == expected);
    require(!evtest_kit_spoiled(http_bench_kit()));
    require(evtest_output_count(&http_bench_kit()->bench) <= 1u);
    if (result == EVTEST_OK) check_kit_output(built);
}

static void run_direct(reader *input, const record *built) {
    const unsigned char *tail = fuzz_edge + FUZZ_TAIL_ROOM - built->tail_bytes;
    bool readable = take_byte(input) % 8u != 0u;
    http_direct_scene scene = {.table = http_bench_scene(), .front = &fuzz_fronts[fuzz_front], .tail = tail,
                               .tail_bytes = built->tail_bytes, .time_us = built->time_us};
    http_model_answer answer;
    uint32_t length;
    scene.read_bytes = readable ? (uint32_t)sizeof(endpoints_state) : (uint32_t)sizeof(endpoints_state) + 8u;
    memcpy(fuzz_edge + FUZZ_TAIL_ROOM - built->tail_bytes, fuzz_tail, built->tail_bytes);
    answer = model_of(built, readable ? &http_bench_scene()->rows : NULL, tail);
    memset(&fuzz_book, 0, sizeof fuzz_book);
    fuzz_book.scratch_bytes = sizeof(http_route_scratch);
    http_direct_run(&scene, built->received ? HTTP_DIRECT_RECEIVED : HTTP_DIRECT_REFUSED,
                    built->received ? (const void *)&built->receipt : (const void *)&built->refusal, &fuzz_book);
    require(fuzz_book.reserves <= 1u && fuzz_book.commits == fuzz_book.reserves);
    require(fuzz_book.reserves == (answer.answers ? 1u : 0u));
    if (!answer.answers) return;
    length = http_model_bytes(answer, fuzz_expected);
    fuzz_expected[length < HTTP_MODEL_ROOM ? length : 0] = '\0';
    require(http_direct_sent(&fuzz_book, conn_of(built), fuzz_expected));
}

static bool kit_chosen(const uint8_t *data, size_t size) {
    uint32_t digest = 2166136261u;
    for (size_t index = 0; index < size; index++) digest = (digest ^ data[index]) * 16777619u;
    return digest % FUZZ_KIT_ONE_IN == 0u;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {.data = data, .size = size, .position = 0};
    uint8_t shape;
    bool through_kit;
    if (size < 4) return 0;
    shape = take_byte(&input);
    through_kit = kit_chosen(data, size);
    ensure_open();
    build_table(&input);
    if (through_kit) require(http_bench_preset() && http_bench_front(&fuzz_fronts[fuzz_front]));
    for (unsigned index = 0; index < 1u + shape % 4u; index++) {
        record built = build_record(&input);
        if (through_kit) deliver(&built);
        run_direct(&input, &built);
    }
    return 0;
}
