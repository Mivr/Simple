#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_direct.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, ROW_BYTES = 2, SHAPES = 5, START_NUMBER = 10, NUMBER_MAX = 9999, TICKS_MOST = 15, RAW_MARK = 0x80,
       MOVE_MARK = 8, RESV_MARK = 0x40, REPEAT_SPECS = 9, REPEAT_FEW = 25, REPEAT_MANY = 100, SKIP_MOST = 756 };

enum { ADJUST_NONE, ADJUST_MOVED, ADJUST_SKIPPED };

static model_page page;
static uint32_t starts[MODEL_ROWS_MAX];
static model_result expected;
static char body_room[BENCH_DOC_ROOM];
static core_buf_t body;

static void require(bool holds) {
    if (!holds) abort();
}

static void put_text(const char *text) { core_buf_put_str(&body, fx_text(text)); }

static void put_fields(const model_row *spec) {
    char ident[37];
    bool named = spec->shape == MODEL_VALID || spec->shape == MODEL_BAD_ID;
    model_id_text(spec->number, ident);
    put_text(spec->shape == MODEL_BAD_ID ? "{\"id\":\"x\"" : "{\"id\":\"");
    if (spec->shape != MODEL_BAD_ID) put_text(ident);
    if (spec->shape != MODEL_BAD_ID) put_text("\"");
    if (spec->shape == MODEL_NAME_NUMBER) put_text(",\"name\":12");
    if (named) put_text(",\"name\":");
    if (named) put_text(model_names[spec->name]);
    put_text("}");
}

static void put_row(const model_row *spec, uint16_t index) {
    if (index > 0) put_text(",");
    starts[index] = (uint32_t)core_buf_str(&body).len;
    if (spec->shape == MODEL_NOT_OBJECT) put_text("7");
    else put_fields(spec);
}

static core_str_t page_body(void) {
    (void)core_buf_init(&body, body_room, sizeof body_room);
    core_buf_put_str(&body, fx_text("{\"result\":[{\"results\":["));
    for (uint16_t index = 0; index < page.count; index++) put_row(&page.rows[index], index);
    if (page.envelope != MODEL_ENVELOPE_CUT) {
        core_buf_put_str(&body, fx_text("],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"success\":"));
        core_buf_put_str(&body, fx_text(page.envelope == MODEL_ENVELOPE_GOOD ? "true}" : "false}"));
    }
    return core_buf_str(&body);
}

static uint16_t repeat_of(const uint8_t *data) {
    if ((data[1] >> 4) != 15 || (data[2] & 3u) != 3) return 1;
    return (data[3] & 1u) != 0 ? REPEAT_MANY : REPEAT_FEW;
}

static void read_rows(const uint8_t *data, size_t size, uint16_t repeat) {
    size_t specs = (size - HEADER_BYTES) / ROW_BYTES;
    if (repeat > 1 && specs > REPEAT_SPECS) specs = REPEAT_SPECS;
    uint16_t number = START_NUMBER;
    for (size_t index = 0; index < specs * repeat && page.count < MODEL_ROWS_MAX; index++) {
        const uint8_t *bytes = data + HEADER_BYTES + (index % specs) * ROW_BYTES;
        model_row *spec = &page.rows[page.count++];
        int step = (int)(bytes[1] & 7u) - 1;
        number = (uint16_t)(number + step < 0 ? 0 : number + step > NUMBER_MAX ? NUMBER_MAX : number + step);
        spec->shape = (uint8_t)(bytes[0] % SHAPES);
        spec->name = (uint8_t)((bytes[1] >> 3) & 3u);
        spec->number = number;
    }
}

static void read_page(const uint8_t *data, size_t size) {
    memset(&page, 0, sizeof page);
    page.envelope = (uint8_t)(data[0] % 3u);
    page.blob = (data[0] & 4u) != 0;
    page.arg.flags = (uint8_t)(data[1] & 7u);
    page.arg.page = (uint16_t)((data[1] >> 3) & 1u);
    model_ident_of(data[2], page.arg.after_row);
    if ((page.arg.flags & D1_PAGE_ISSUED_ANY) != 0) model_ident_of(data[3], page.arg.after_issued);
    read_rows(data, size, repeat_of(data));
}

static bool move_resume(uint8_t selector) {
    d1_parse_next next;
    const unsigned char *record = direct_record(D1_PARSE_NEXT, 0, NULL, NULL);
    uint32_t delta = 1u + ((selector >> 1) & 7u);
    if (record == NULL) return false;
    memcpy(&next, record, sizeof next);
    next.offset = (selector & 1u) != 0 ? next.offset - delta : next.offset + delta;
    require(d1_parse_direct_fold(D1_PARSE_NEXT, &next, sizeof next) != 0);
    return true;
}

static bool skip_ahead(void) {
    d1_parse_next next;
    const unsigned char *record = direct_record(D1_PARSE_NEXT, 0, NULL, NULL);
    uint32_t rows = (uint32_t)(page.count - 1) / D1_PARSE_SLICE_ROWS * D1_PARSE_SLICE_ROWS;
    if (rows > SKIP_MOST) rows = SKIP_MOST;
    if (record == NULL || rows <= D1_PARSE_SLICE_ROWS) return false;
    memcpy(&next, record, sizeof next);
    next.rows = rows;
    next.offset = starts[rows];
    require(d1_parse_direct_fold(D1_PARSE_NEXT, &next, sizeof next) != 0);
    return true;
}

static int adjust(const uint8_t *data) {
    if ((data[0] & MOVE_MARK) != 0 && move_resume(data[3])) return ADJUST_MOVED;
    if (repeat_of(data) > 1 && skip_ahead()) return ADJUST_SKIPPED;
    return ADJUST_NONE;
}

static void walk_to_result(void) {
    for (uint32_t tick = 0; tick < TICKS_MOST && !direct_result(NULL); tick++) require(direct_tick());
    require(d1_parse_direct_count(D1_OUTCALL_RESULT) == 1);
}

static bool is_put(uint32_t index) {
    uint16_t kind = 0;
    uint32_t length = 0;
    (void)direct_at(index, &kind, &length);
    return kind != D1_OUTCALL_RESULT && kind != D1_PARSE_NEXT && kind != D1_PARSE_SLICE && kind != D1_CLOCK_WAKE;
}

static uint32_t count_puts(uint32_t *head) {
    uint32_t total = 0;
    bool paused = false;
    for (uint32_t index = 0; index < d1_parse_direct_total(); index++) {
        uint16_t kind = 0;
        uint32_t length = 0;
        (void)direct_at(index, &kind, &length);
        paused = paused || kind == D1_PARSE_NEXT;
        total += is_put(index) ? 1u : 0u;
        *head += is_put(index) && !paused ? 1u : 0u;
    }
    return total;
}

static void compare_one(uint32_t index, const model_record *want) {
    uint16_t kind = 0;
    uint32_t length = 0;
    const unsigned char *bytes = direct_at(index, &kind, &length);
    require(kind == want->kind && length == (uint32_t)want->fixed_bytes + want->tail_bytes);
    require(memcmp(bytes, want->fixed, want->fixed_bytes) == 0);
    require(memcmp(bytes + want->fixed_bytes, want->tail, want->tail_bytes) == 0);
}

static uint32_t compare_records(int mode) {
    uint32_t head = 0, seen = 0;
    uint32_t total = count_puts(&head);
    if (mode != ADJUST_SKIPPED) head = total;
    require(total <= expected.record_count && (mode != ADJUST_NONE || total == expected.record_count));
    for (uint32_t index = 0; index < d1_parse_direct_total(); index++) {
        if (!is_put(index)) continue;
        compare_one(index, &expected.records[seen < head ? seen : expected.record_count - total + seen]);
        seen++;
    }
    return total;
}

static void check_whole(const outcall_result *result, int mode) {
    require(result->outcome == expected.outcome && result->commands == expected.commands);
    require(memcmp(result->done_arg, expected.done, sizeof expected.done) == 0);
    (void)compare_records(mode);
}

static void check_moved(const outcall_result *result) {
    static const uint8_t zero[OUTCALL_DONE_ARG_BYTES];
    uint32_t seen = compare_records(ADJUST_MOVED);
    require(result->outcome == OUTCALL_OUTCOME_BAD_ANSWER && result->commands == seen);
    require(memcmp(result->done_arg, zero, sizeof zero) == 0);
}

static void answer_again(void) {
    uint32_t before = d1_parse_direct_total();
    require(direct_answer_inline(BENCH_HTTP_OK, fx_text("{}")) && d1_parse_direct_total() == before);
}

static void model_case(const uint8_t *data, size_t size) {
    outcall_result result;
    core_str_t text;
    int mode;
    read_page(data, size);
    model_series(&page, &expected);
    text = page_body();
    require(d1_parse_direct_open() && d1_parse_direct_go(D1_OP_SERIES, &page.arg) != 0);
    require(page.blob ? direct_answer_blob(text) : direct_answer_inline(BENCH_HTTP_OK, text));
    mode = adjust(data);
    walk_to_result();
    require(direct_result(&result) && direct_most_windows() <= 1);
    if (mode == ADJUST_MOVED) check_moved(&result);
    else check_whole(&result, mode);
    answer_again();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    if ((data[0] & (RAW_MARK | RESV_MARK)) == (RAW_MARK | RESV_MARK)) fuzz_resv_case(data, size);
    else if ((data[0] & RAW_MARK) != 0) fuzz_raw_case(data, size);
    else model_case(data, size);
    return 0;
}
