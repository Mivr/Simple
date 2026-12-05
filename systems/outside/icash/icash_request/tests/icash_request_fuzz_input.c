#include <string.h>

#include "systems/outside/icash/icash_request/tests/icash_request_fuzz_input.h"

enum { TIME_POOL = 11, CALL_POOL = 5, NAME_POOL = 7, GROUP_POOL = 6, PRICE_POOL = 6, WIDE_POOL = 4, STATUS_POOL = 5 };

static const int64_t times[TIME_POOL] = {INT64_MIN, -1, 0, 1, BENCH_NOW, BENCH_NOW + 1, 7258031999, 7258032000,
                                         INT64_MAX, 604800, 86400};
static const uint32_t calls[CALL_POOL] = {0, 1, 2, UINT32_MAX - 1, UINT32_MAX};
static const char *const texts[NAME_POOL] = {"", "Мохито", "a&b=c%d+e f", "\xff\xfe\x01\x7f", "Кафе", "INV-41",
                                             "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW"};
static const uint32_t groups[GROUP_POOL] = {0, 9, 12, 0x80000001u, 0x7FFFFFFFu, UINT32_MAX};
static const int32_t prices[PRICE_POOL] = {INT32_MIN, -5, 0, 650, 100000, INT32_MAX};
static const uint32_t wide[WIDE_POOL] = {0, 1, 41, UINT32_MAX};
static const uint16_t statuses[STATUS_POOL] = {0, 200, 599, 600, UINT16_MAX};

uint8_t fuzz_byte(fuzz_input *input) { return input->place < input->size ? input->data[input->place++] : 0; }

uint32_t fuzz_u32(fuzz_input *input) {
    uint32_t value = 0;
    for (int shift = 0; shift < 32; shift += 8) value |= (uint32_t)fuzz_byte(input) << shift;
    return value;
}

int64_t fuzz_time(fuzz_input *input) { return times[fuzz_byte(input) % TIME_POOL]; }

static void text_into(fuzz_input *input, char *place, size_t cap) {
    const char *text = texts[fuzz_byte(input) % NAME_POOL];
    size_t length = strlen(text);
    memset(place, 0, cap);
    memcpy(place, text, length < cap ? length : cap);
}

static void put(fuzz_record *record, uint16_t kind, const void *payload, uint32_t length) {
    record->kind = kind;
    record->length = length;
    memcpy(record->payload, payload, length);
}

static void change_set(fuzz_input *input, fuzz_record *record, uint8_t kind) {
    pos_change_set set = {.change = 1u + fuzz_byte(input) % 4u, .rev = fuzz_byte(input) % 3u};
    set.key = 1u + fuzz_byte(input) % 5u;
    set.price_cents = prices[fuzz_byte(input) % PRICE_POOL];
    set.group = groups[fuzz_byte(input) % GROUP_POOL];
    set.tax_group = wide[fuzz_byte(input) % WIDE_POOL];
    set.unit = wide[fuzz_byte(input) % WIDE_POOL];
    set.kind = kind;
    set.mask = fuzz_byte(input);
    set.forbid = fuzz_byte(input) % 3u;
    put(record, OUTSIDE_FOREIGN_POS_CHANGE_SET, &set, sizeof set);
}

static void item_or_name(fuzz_input *input, fuzz_record *record, bool item) {
    pos_item_set set = {.key = 1u + fuzz_byte(input) % 5u, .pos_id = wide[fuzz_byte(input) % WIDE_POOL]};
    pos_change_named named = {.change = 1u + fuzz_byte(input) % 4u};
    text_into(input, set.inv, sizeof set.inv);
    text_into(input, named.name, sizeof named.name);
    if (item) put(record, OUTSIDE_FOREIGN_POS_ITEM_SET, &set, sizeof set);
    else put(record, OUTSIDE_FOREIGN_POS_CHANGE_NAMED, &named, sizeof named);
}

static uint32_t group_of(fuzz_input *input) {
    uint8_t pick = fuzz_byte(input);
    if ((pick & 0x80) == 0 || input->tie_group == 0) input->tie_group = groups[pick % GROUP_POOL];
    return input->tie_group;
}

static void group_fact(fuzz_input *input, fuzz_record *record, bool listed) {
    pos_group named = {.group = group_of(input), .flags = fuzz_byte(input) % 2u};
    pos_category_set set = {.group = named.group, .order = prices[fuzz_byte(input) % PRICE_POOL]};
    set.flags = (uint8_t)(fuzz_byte(input) & POS_CATEGORY_SET_FLAGS_ALL);
    text_into(input, named.name, sizeof named.name);
    if (listed) put(record, OUTSIDE_FOREIGN_POS_CATEGORY_SET, &set, sizeof set);
    else put(record, OUTSIDE_FOREIGN_POS_GROUP_SET, &named, sizeof named);
}

static void category_change(fuzz_input *input, fuzz_record *record) {
    pos_category_change_set set = {.change = 1u + fuzz_byte(input) % 4u, .rev = fuzz_byte(input) % 3u};
    set.group = group_of(input);
    input->tie_change = set.change;
    input->tie_rev = (uint8_t)set.rev;
    set.order = (uint16_t)(fuzz_byte(input) * 40u);
    set.kind = fuzz_byte(input) % 4u;
    set.mask = fuzz_byte(input) % 4u;
    text_into(input, set.name, sizeof set.name);
    put(record, OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &set, sizeof set);
}

static void ending(fuzz_input *input, fuzz_record *record, uint8_t pick) {
    pos_failure failure = {.change = 1u + fuzz_byte(input) % 4u, .rev = fuzz_byte(input) % 3u};
    pos_category_applied applied = {.change = failure.change, .rev = failure.rev, .group = groups[fuzz_byte(input) % 6]};
    applied.pos_group = groups[fuzz_byte(input) % GROUP_POOL];
    applied.outcome = 1u + fuzz_byte(input) % 2u;
    if (pick == 0) put(record, OUTSIDE_FOREIGN_POS_CHANGE_FAILED, &failure, sizeof failure);
    if (pick == 1) put(record, OUTSIDE_FOREIGN_POS_CATEGORY_FAILED, &failure, sizeof failure);
    if (pick == 2) put(record, OUTSIDE_FOREIGN_POS_CATEGORY_APPLIED, &applied, sizeof applied);
}

void fuzz_money_fact(fuzz_input *input, fuzz_record *record) {
    uint8_t pick = fuzz_byte(input) % 9u;
    if (pick <= 1) change_set(input, record, (uint8_t)(pick + 1u));
    else if (pick <= 3) item_or_name(input, record, pick == 2);
    else if (pick <= 5) group_fact(input, record, pick == 5);
    else if (pick == 6) category_change(input, record);
    else ending(input, record, fuzz_byte(input) % 3u);
}

size_t fuzz_scenario(fuzz_input *input, fuzz_record *records) {
    uint32_t group = groups[fuzz_byte(input) % GROUP_POOL];
    pos_group named = {.group = group};
    pos_category_set listed = {.group = group, .order = prices[fuzz_byte(input) % PRICE_POOL]};
    pos_category_change_set set = {.change = 1u + fuzz_byte(input) % 4u, .rev = fuzz_byte(input) % 3u, .group = group};
    set.kind = POS_CHANGE_UPDATE;
    set.mask = POS_CATEGORY_FIELD_NAME;
    text_into(input, named.name, sizeof named.name);
    text_into(input, set.name, sizeof set.name);
    put(&records[0], OUTSIDE_FOREIGN_POS_GROUP_SET, &named, sizeof named);
    put(&records[1], OUTSIDE_FOREIGN_POS_CATEGORY_SET, &listed, sizeof listed);
    put(&records[2], OUTSIDE_FOREIGN_POS_CATEGORY_CHANGE_SET, &set, sizeof set);
    input->tie_group = group;
    input->tie_change = set.change;
    input->tie_rev = (uint8_t)set.rev;
    return FUZZ_SCENARIO_RECORDS;
}

static icash_arg arg_of(fuzz_input *input) {
    icash_arg arg = {.now_utc = fuzz_time(input), .from_utc = fuzz_time(input)};
    uint8_t spoil = fuzz_byte(input);
    arg.offset = wide[fuzz_byte(input) % WIDE_POOL];
    arg.item_id = fuzz_byte(input) % 6u;
    arg.rev = fuzz_byte(input) % 3u;
    arg.flags = fuzz_byte(input);
    arg.group = groups[fuzz_byte(input) % GROUP_POOL];
    if ((spoil & 0xF0) == 0xF0) arg.reserved[spoil % 3u] = 1;
    if (spoil == 0xEF) arg.reserved_tail = 1;
    if ((spoil & 3) == 2) {
        arg.item_id = input->tie_change;
        arg.rev = input->tie_rev;
        arg.group = input->tie_group;
    }
    return arg;
}

outcall_go fuzz_go(fuzz_input *input, bool kit) {
    uint8_t operation = fuzz_byte(input);
    uint8_t service = fuzz_byte(input);
    icash_arg arg = arg_of(input);
    outcall_go outgoing = bench_go_of(operation == 0xFF ? (uint16_t)fuzz_u32(input) : (uint16_t)(operation % 12u), &arg);
    if ((service & 0xF0) == 0xF0) outgoing.service = service & 0x0F;
    outgoing.budget_ms = kit ? fuzz_u32(input) % 15001u : fuzz_u32(input);
    outgoing.starts = fuzz_byte(input);
    return outgoing;
}

static void done_record(fuzz_input *input, fuzz_record *record) {
    outcall_done done = {.call = calls[fuzz_byte(input) % CALL_POOL], .service = (fuzz_byte(input) & 7) == 7 ? 2 : 1};
    icash_done result = {.answer = fuzz_byte(input) % 13u, .newest_utc = fuzz_time(input)};
    uint8_t operation = fuzz_byte(input);
    done.operation = (operation & 1) != 0 ? 0 : (uint16_t)(operation % 12u);
    done.outcome = fuzz_byte(input);
    if (done.outcome > 230) done.outcome = 255;
    else done.outcome %= 11u;
    done.http_status = statuses[fuzz_byte(input) % STATUS_POOL];
    memcpy(done.done_arg, &result, sizeof done.done_arg);
    put(record, ICASH_OUTCALL_DONE, &done, sizeof done);
}

void fuzz_session_record(fuzz_input *input, fuzz_record *record) {
    uint8_t pick = fuzz_byte(input) % 4u;
    outcall_want want = {.call = calls[fuzz_byte(input) % CALL_POOL], .service = 1};
    outcall_go outgoing;
    ev_started started = {.starts = 1};
    if (pick == 0) {
        outgoing = fuzz_go(input, false);
        put(record, ICASH_OUTCALL_GO, &outgoing, sizeof outgoing);
    } else if (pick == 1) {
        want.operation = fuzz_byte(input) % 3u;
        put(record, ICASH_OUTCALL_WANT, &want, sizeof want);
    } else if (pick == 2) {
        done_record(input, record);
    } else {
        put(record, EV_KIND_STARTED, &started, sizeof started);
    }
}

void fuzz_raw_session(fuzz_input *input, icash_request_session *session) {
    static const int64_t nonces[] = {INT64_MIN, -1, 0, BENCH_NOW - 1, BENCH_NOW, INT64_MAX - 3600, INT64_MAX - 1, INT64_MAX};
    unsigned char *bytes = (unsigned char *)session;
    uint8_t mode = fuzz_byte(input);
    memset(session, 0, sizeof *session);
    if ((mode & 1) != 0) {
        for (size_t place = 0; place < sizeof *session; place++) bytes[place] = fuzz_byte(input);
    }
    if ((mode & 2) != 0) session->session = (mode & 4) != 0 ? 1 : 0;
    if ((mode & 8) != 0) session->last_nonce = nonces[(mode >> 4) % 8u];
}
