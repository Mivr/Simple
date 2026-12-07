#include <string.h>

#include "systems/outside/viva/viva_parse/tests/viva_parse_fuzz.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum {
    HEADER_BYTES = 4,
    ROW_BYTES = 2,
    STATE_MARK = 0x80,
    MOVE_MARK = 0x40,
    KIT_MARKS = 0x38,
    BLOB_MARK = 4,
    REPEAT_SPECS = 9,
    PLAIN_SPECS = 2 * VIVA_PARSE_SLICE_ROWS + 8,
    REPEAT_FEW = 70,
    REPEAT_MANY = 100,
    TICKS_MOST = VIVA_PARSE_SLICES_MAX + 2,
    LIFT_MARK = 0x80,
    LIFT_LEAST = 6
};

static model_page page;
static model_result expected;
static bank_wallet_txn found[MODEL_ROWS_MAX];
static uint32_t found_count;
static outcall_result result;
static bool resulted;
static _Alignas(8) unsigned char answer_room[OUTCALL_ANSWERED_BYTES + OUTCALL_ANSWERED_TAIL_MAX];

static uint16_t repeat_of(const uint8_t *data) {
    if ((data[1] >> 4) != 15 || (data[2] & 3u) != 3) return 1;
    return (data[3] & 1u) != 0 ? REPEAT_MANY : REPEAT_FEW;
}

static void read_row(const uint8_t *bytes, model_row *row, uint32_t number) {
    row->shape = (uint8_t)(bytes[0] % MODEL_SHAPES);
    row->wallet = (uint8_t)(1u + (bytes[0] >> 3));
    row->text = (uint8_t)(bytes[1] % MODEL_TEXTS);
    row->cents = (int16_t)(((int32_t)bytes[1] - 128) * 37);
    row->number = number;
}

static void read_page(const uint8_t *data, size_t size) {
    size_t specs = (size - HEADER_BYTES) / ROW_BYTES;
    uint16_t repeat = repeat_of(data);
    memset(&page, 0, sizeof page);
    page.envelope = (uint8_t)(data[0] % MODEL_ENVELOPES);
    page.blob = (data[0] & BLOB_MARK) != 0;
    if (repeat > 1 && specs > REPEAT_SPECS) specs = REPEAT_SPECS;
    if (specs > PLAIN_SPECS) specs = PLAIN_SPECS;
    for (size_t index = 0; index < specs * repeat && page.count < MODEL_ROWS_MAX; index++) {
        const uint8_t *bytes = data + HEADER_BYTES + (index % specs) * ROW_BYTES;
        read_row(bytes, &page.rows[page.count], page.count + 1u);
        page.count++;
    }
}

static void take_record(uint16_t kind, const unsigned char *payload, uint32_t length) {
    if (kind == VIVA_OUTCALL_RESULT) {
        viva_parse_fuzz_require(!resulted && length == sizeof result);
        memcpy(&result, payload, sizeof result);
        resulted = true;
        return;
    }
    if (kind == VIVA_PARSE_NEXT || kind == VIVA_PARSE_SLICE) return;
    viva_parse_fuzz_require(kind == OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN && length == sizeof found[0]);
    viva_parse_fuzz_require(found_count < MODEL_ROWS_MAX);
    memcpy(&found[found_count++], payload, sizeof found[0]);
}

static void take_host_outputs(void) {
    for (uint32_t index = 0; index < host_outputs(); index++) {
        const fuzz_output *made = host_output_at(index);
        take_record(made->head.kind, made->payload, made->head.len);
    }
}

static void take_bench_outputs(void) {
    uint32_t seen[2] = {0, 0};
    for (uint32_t index = 0; index < viva_parse_bench_total(); index++) {
        uint32_t length = 0;
        uint16_t kind = bench_kind_at(index);
        uint32_t nth = kind == OUTSIDE_FOREIGN_BANK_WALLET_PUT_TXN ? seen[0]++ : 0u;
        if (kind == VIVA_OUTCALL_RESULT) nth = seen[1]++;
        if (kind == VIVA_PARSE_NEXT || kind == VIVA_PARSE_SLICE) continue;
        take_record(kind, viva_parse_bench_record(kind, nth, &length, NULL), length);
    }
}

static bool broken_at(uint32_t offset, core_str_t body) {
    uint32_t place = offset;
    while (place > 0 && place <= body.len && (body.ptr[place - 1u] == ' ' || body.ptr[place - 1u] == '\n')) place--;
    return place == 0 || place > body.len || body.ptr[place - 1u] != ',';
}

static int move_offset(viva_parse_walk *walk, uint8_t selector, core_str_t body) {
    uint32_t delta = 1u + ((selector >> 1) & 7u);
    if (walk->walking == 0) return 0;
    walk->next.offset = (selector & 1u) != 0 ? walk->next.offset - delta : walk->next.offset + delta;
    return broken_at(walk->next.offset, body) ? 1 : -1;
}

static int lift_slices(viva_parse_walk *walk, uint8_t selector) {
    uint32_t lifted = LIFT_LEAST + ((selector >> 4) & 7u);
    uint32_t slices = (page.count + VIVA_PARSE_SLICE_ROWS - 1u) / VIVA_PARSE_SLICE_ROWS;
    if (walk->walking == 0) return 0;
    walk->slices = (uint8_t)lifted;
    return slices >= 3u && lifted + slices - 3u >= VIVA_PARSE_SLICES_MAX - 1u ? 1 : 0;
}

static int adjust(viva_parse_walk *walk, const uint8_t *data, core_str_t body) {
    if ((data[0] & MOVE_MARK) == 0) return 0;
    if ((data[3] & LIFT_MARK) != 0) return lift_slices(walk, data[3]);
    return move_offset(walk, data[3], body);
}

static uint32_t answer_of(core_str_t body, uint32_t *tail) {
    outcall_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.go_seq = 1;
    answered.status = BENCH_HTTP_OK;
    answered.exchanged = 1;
    answered.in_blob = page.blob ? 1 : 0;
    memset(answered.blob_hash, 0x5A, sizeof answered.blob_hash);
    answered.body_bytes = page.blob ? 0u : (uint32_t)body.len;
    memcpy(answer_room, &answered, sizeof answered);
    if (!page.blob) memcpy(answer_room + sizeof answered, body.ptr, body.len);
    *tail = answered.body_bytes;
    return (uint32_t)sizeof answered + answered.body_bytes;
}

static void direct_go(void) {
    static const unsigned char hash[VIVA_HASH_BYTES] = {
        0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A,
        0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A};
    outcall_go sent;
    viva_arg arg = bench_window_arg();
    arg.page = 1;
    memset(&sent, 0, sizeof sent);
    sent.call = BENCH_CALL;
    sent.operation = VIVA_OP_ACCOUNT_TXNS;
    memcpy(sent.arg, &arg, sizeof arg);
    host_reset();
    host_set_blob(hash, fx_doc());
    host_fold(VIVA_OUTCALL_GO, &sent, sizeof sent);
}

static int direct_walk(const uint8_t *data, core_str_t body) {
    uint32_t tail = 0;
    uint32_t length = answer_of(body, &tail);
    clock_tick tick = {0};
    int moved = 0;
    direct_go();
    host_deliver(VIVA_OUTCALL_ANSWERED, answer_room, length, tail);
    take_host_outputs();
    moved = adjust(host_walk(), data, body);
    for (uint32_t turn = 0; turn < TICKS_MOST && host_walk()->walking != 0; turn++) {
        host_deliver(VIVA_CLOCK_TICK, (const unsigned char *)&tick, sizeof tick, 0);
        viva_parse_fuzz_require(host_outputs() == 1 && host_output_at(0)->head.kind == VIVA_PARSE_SLICE);
        host_follow(0);
        take_host_outputs();
    }
    host_deliver(VIVA_OUTCALL_ANSWERED, answer_room, length, tail);
    viva_parse_fuzz_require(host_outputs() == 0);
    return moved;
}

static int kit_walk(const uint8_t *data, core_str_t body) {
    viva_arg arg = bench_window_arg();
    int moved = 0;
    static viva_parse_walk walk;
    arg.page = 1;
    viva_parse_fuzz_require(viva_parse_bench_open() && bench_go(VIVA_OP_ACCOUNT_TXNS, &arg) != 0);
    viva_parse_fuzz_require((page.blob ? bench_answer_blob(200, body) : viva_parse_bench_answer(200, body)) == EVTEST_OK);
    walk = *bench_walk();
    moved = adjust(&walk, data, body);
    if ((data[0] & MOVE_MARK) != 0) viva_parse_fuzz_require(evtest_kit_preset(viva_parse_bench_kit(), "viva.walk", &walk, sizeof walk) == EVTEST_OK);
    (void)viva_parse_bench_finish(1);
    viva_parse_fuzz_require(bench_blob_reads_most() <= 1);
    take_bench_outputs();
    bench_forget();
    viva_parse_fuzz_require(viva_parse_bench_answer(200, fx_json("[]")) == EVTEST_OK && viva_parse_bench_total() == 0);
    return moved;
}

static void compare_found(uint32_t most) {
    viva_parse_fuzz_require(found_count <= most);
    for (uint32_t index = 0; index < found_count; index++) {
        viva_parse_fuzz_require(memcmp(&found[index], &expected.puts[index], sizeof found[index]) == 0);
    }
}

static void check_whole(void) {
    viva_parse_fuzz_require(result.outcome == expected.outcome && result.commands == expected.commands);
    viva_parse_fuzz_require(memcmp(result.done_arg, &expected.done, sizeof expected.done) == 0);
    viva_parse_fuzz_require(found_count == expected.put_count);
    compare_found(expected.put_count);
}

static void check_moved(void) {
    viva_done done;
    memset(&done, 0, sizeof done);
    done.from_utc = BENCH_WINTER_FROM;
    done.to_utc = BENCH_WINTER_TO;
    done.answer = VIVA_ANSWER_MALFORMED;
    viva_parse_fuzz_require(result.outcome == OUTCALL_OUTCOME_BAD_ANSWER && result.commands == 0);
    viva_parse_fuzz_require(memcmp(result.done_arg, &done, sizeof done) == 0);
    compare_found(expected.put_count);
}

static void page_case(const uint8_t *data, size_t size) {
    core_str_t body;
    int moved;
    read_page(data, size);
    body = model_page_body(&page);
    if (body.len > OUTCALL_ANSWERED_TAIL_MAX) page.blob = true;
    model_page_expect(&page, &expected);
    found_count = 0;
    resulted = false;
    if ((data[0] & KIT_MARKS) == KIT_MARKS && page.count <= PLAIN_SPECS) moved = kit_walk(data, body);
    else moved = direct_walk(data, body);
    viva_parse_fuzz_require(resulted);
    if (moved > 0) check_moved();
    else if (moved == 0) check_whole();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    if ((data[0] & STATE_MARK) != 0) fuzz_state_case(data, size);
    else page_case(data, size);
    return 0;
}
