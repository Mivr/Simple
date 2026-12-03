#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_direct.h"
#include "systems/outside/d1/d1_parse/tests/d1_parse_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 4, ROW_BYTES = 2, SHAPES = 5, START_NUMBER = 10, NUMBER_MAX = 9999, TICKS_MOST = 15, RAW_MARK = 0x80 };

static model_page page;
static model_result expected;
static char body_room[BENCH_DOC_ROOM];
static core_buf_t body;

static void require(bool holds) {
    if (!holds) abort();
}

static void put_row(const model_row *spec, bool first) {
    char ident[37];
    model_id_text(spec->number, ident);
    if (!first) core_buf_put_str(&body, fx_text(","));
    if (spec->shape == MODEL_NOT_OBJECT) {
        core_buf_put_str(&body, fx_text("7"));
        return;
    }
    core_buf_put_str(&body, fx_text(spec->shape == MODEL_BAD_ID ? "{\"id\":\"x\"" : "{\"id\":\""));
    if (spec->shape != MODEL_BAD_ID) core_buf_put_str(&body, fx_text(ident));
    if (spec->shape != MODEL_BAD_ID) core_buf_put_str(&body, fx_text("\""));
    if (spec->shape == MODEL_NAME_NUMBER) core_buf_put_str(&body, fx_text(",\"name\":12"));
    if (spec->shape == MODEL_VALID || spec->shape == MODEL_BAD_ID) core_buf_put_str(&body, fx_text(",\"name\":"));
    if (spec->shape == MODEL_VALID || spec->shape == MODEL_BAD_ID) core_buf_put_str(&body, fx_text(model_names[spec->name]));
    core_buf_put_str(&body, fx_text("}"));
}

static core_str_t page_body(void) {
    (void)core_buf_init(&body, body_room, sizeof body_room);
    core_buf_put_str(&body, fx_text("{\"result\":[{\"results\":["));
    for (uint16_t index = 0; index < page.count; index++) put_row(&page.rows[index], index == 0);
    if (page.envelope != MODEL_ENVELOPE_CUT) {
        core_buf_put_str(&body, fx_text("],\"success\":true,\"meta\":{\"changes\":0}}],\"errors\":[],\"success\":"));
        core_buf_put_str(&body, fx_text(page.envelope == MODEL_ENVELOPE_GOOD ? "true}" : "false}"));
    }
    return core_buf_str(&body);
}

static void read_page(const uint8_t *data, size_t size) {
    uint16_t number = START_NUMBER;
    memset(&page, 0, sizeof page);
    page.envelope = (uint8_t)(data[0] % 3u);
    page.blob = (data[0] & 4u) != 0;
    page.arg.flags = (uint8_t)(data[1] & 7u);
    page.arg.page = (uint16_t)((data[1] >> 3) & 1u);
    model_ident_of(data[2], page.arg.after_row);
    if ((page.arg.flags & D1_PAGE_ISSUED_ANY) != 0) model_ident_of(data[3], page.arg.after_issued);
    for (size_t place = HEADER_BYTES; place + ROW_BYTES <= size && page.count < MODEL_ROWS_MAX; place += ROW_BYTES) {
        model_row *spec = &page.rows[page.count++];
        int step = (int)(data[place + 1] & 7u) - 1;
        number = (uint16_t)(number + step < 0 ? 0 : number + step > NUMBER_MAX ? NUMBER_MAX : number + step);
        spec->shape = (uint8_t)(data[place] % SHAPES);
        spec->name = (uint8_t)((data[place + 1] >> 3) & 3u);
        spec->number = number;
    }
}

static void walk_to_result(void) {
    for (uint32_t tick = 0; tick < TICKS_MOST && !direct_result(NULL); tick++) require(direct_tick());
    require(direct_count(D1_OUTCALL_RESULT) == 1);
}

static void compare_records(void) {
    uint32_t seen = 0;
    for (uint32_t index = 0; index < direct_total(); index++) {
        uint16_t kind = 0;
        uint32_t length = 0;
        const unsigned char *bytes = direct_at(index, &kind, &length);
        const model_record *want = &expected.records[seen];
        if (kind == D1_OUTCALL_RESULT || kind == D1_PARSE_NEXT) continue;
        require(seen < expected.record_count && kind == want->kind);
        require(length == (uint32_t)want->fixed_bytes + want->tail_bytes);
        require(memcmp(bytes, want->fixed, want->fixed_bytes) == 0);
        require(memcmp(bytes + want->fixed_bytes, want->tail, want->tail_bytes) == 0);
        seen++;
    }
    require(seen == expected.record_count);
}

static void model_case(const uint8_t *data, size_t size) {
    outcall_result result;
    core_str_t text;
    read_page(data, size);
    model_series(&page, &expected);
    text = page_body();
    require(direct_open() && direct_go(D1_OP_SERIES, &page.arg) != 0);
    require(page.blob ? direct_answer_blob(text) : direct_answer_inline(BENCH_HTTP_OK, text));
    walk_to_result();
    require(direct_result(&result));
    require(result.outcome == expected.outcome && result.commands == expected.commands);
    require(memcmp(result.done_arg, expected.done, sizeof expected.done) == 0);
    require(direct_most_windows() <= 1);
    compare_records();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    if ((data[0] & RAW_MARK) != 0) fuzz_raw_case(data, size);
    else model_case(data, size);
    return 0;
}
