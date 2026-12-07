#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/people/people/tests/people_direct.h"
#include "systems/venue/people/people/tests/people_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, OPS_MAX = 3, OP_KINDS = 11, VARIANTS = 8 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} reader;

static model_output expected;
static model_case current;
static unsigned char sent[MODEL_TEXT * 2];

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(reader *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

static uint32_t next_u32(reader *input) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4u; index++) value |= (uint32_t)next_byte(input) << (8u * index);
    return value;
}

static void fill(model_span *span, const char *text, uint32_t bytes) {
    memset(span, 0, sizeof *span);
    span->bytes = bytes < MODEL_TEXT ? bytes : MODEL_TEXT;
    memcpy(span->text, text, span->bytes);
}

static void fill_repeat(model_span *span, char letter, uint32_t bytes) {
    memset(span, 0, sizeof *span);
    span->bytes = bytes < MODEL_TEXT ? bytes : MODEL_TEXT;
    memset(span->text, letter, span->bytes);
}

static void make_long_email(model_span *span, uint8_t variant, uint8_t seed) {
    fill_repeat(span, 'e', 57u + (variant == 6u ? 1u : 0u) + seed % 2u * 8u);
    memcpy(span->text + span->bytes - 7u, "@x.test", 7);
}

static void make_plain_email(model_span *span, uint8_t variant) {
    if (variant == 2) fill(span, "plainstring", 11);
    if (variant == 3) fill(span, "a@b@c.test", 10);
    if (variant == 4) fill(span, "sp ace@x.test", 13);
    if (variant == 7) memset(span, 0, sizeof *span);
}

static void make_email(model_span *span, reader *input) {
    uint8_t variant = next_byte(input) % VARIANTS;
    uint8_t seed = next_byte(input);
    char text[40];
    int written = snprintf(text, sizeof text, "u%u@x.test", seed % 9u);
    if (variant == 0) fill(span, text, (uint32_t)written);
    if (variant == 1) {
        *span = model_email_of(current.people, seed % 6u + 1u);
        if (span->bytes > 0 && (seed & 0x80u) != 0) span->text[0] ^= 0x20u;
    }
    if (variant == 5 || variant == 6) make_long_email(span, variant, seed);
    make_plain_email(span, variant);
}

static void make_name(model_span *span, reader *input) {
    uint8_t variant = next_byte(input) % VARIANTS;
    uint8_t seed = next_byte(input);
    char text[40];
    if (variant == 0) {
        int written = snprintf(text, sizeof text, "Name %u", seed % 9u);
        fill(span, text, (uint32_t)written);
    }
    if (variant == 1) *span = model_name_of(current.people, seed % 6u + 1u);
    if (variant == 2) fill(span, " lead", 5);
    if (variant == 3) fill(span, "bad\x01" "ctl", 7);
    if (variant == 4) fill(span, "bad\xC0\x80" "utf", 8);
    if (variant == 5) {
        memset(span, 0, sizeof *span);
        span->bytes = (seed % 33u) * 2u;
        for (uint32_t index = 0; index < span->bytes; index += 2u) memcpy(span->text + index, "\xD0\x94", 2);
    }
    if (variant == 6) fill_repeat(span, 'n', 65);
    if (variant == 7) memset(span, 0, sizeof *span);
}

static uint32_t make_person(reader *input) {
    uint8_t choice = next_byte(input) % 7u;
    uint32_t raw = next_u32(input);
    uint32_t count = current.people->n_people;
    if (choice == 0) return count < UINT32_MAX ? count + 1u : count;
    if (choice == 1) return 0;
    if (choice == 2) return raw % 6u + 1u;
    if (choice == 3) return PEOPLE_CAP + raw % 3u;
    if (choice == 4) return UINT32_MAX;
    return choice == 5 ? count : raw;
}

static void clip(model_span *span, uint32_t limit) {
    if (span->bytes > limit) span->bytes = limit;
}

static void clip_pair(model_span *first, model_span *second) {
    clip(first, PEOPLE_TEXT_MAX);
    clip(second, PEOPLE_TEXT_MAX - first->bytes);
}

static uint32_t join(const model_span *first, const model_span *second) {
    memcpy(sent, first->text, first->bytes);
    memcpy(sent + first->bytes, second->text, second->bytes);
    return first->bytes + second->bytes;
}

static model_span stored_name;
static model_span stored_email;
static model_span none;

static void stored_added(uint32_t person) {
    people_added added;
    bench_payload payload;
    clip_pair(&stored_name, &stored_email);
    added = (people_added){.person = person, .name_bytes = (uint16_t)stored_name.bytes,
                           .email_bytes = (uint16_t)stored_email.bytes};
    payload = (bench_payload){PEOPLE_ADDED, &added, sizeof added, sent, join(&stored_name, &stored_email)};
    require(people_bench_fold_payload(&payload) == EVTEST_OK);
}

static void stored_text(uint8_t kind, uint32_t person) {
    people_named named;
    people_email_set set;
    bench_payload payload;
    clip(&stored_name, PEOPLE_NAME_MAX);
    clip(&stored_email, PEOPLE_EMAIL_MAX);
    named = (people_named){.person = person, .name_bytes = (uint16_t)stored_name.bytes};
    set = (people_email_set){.person = person, .email_bytes = (uint16_t)stored_email.bytes};
    payload = (bench_payload){PEOPLE_NAMED, &named, sizeof named, sent, join(&stored_name, &none)};
    if (kind == 2) payload = (bench_payload){PEOPLE_EMAIL_SET, &set, sizeof set, sent, join(&none, &stored_email)};
    require(people_bench_fold_payload(&payload) == EVTEST_OK);
}

static void stored_flag(uint8_t kind, uint32_t person) {
    people_removed removed = {.person = person};
    people_rejected rejected = {.person = person, .holder = stored_name.bytes,
                                .request = (uint8_t)(1u + stored_name.bytes % 4u),
                                .reason = (uint8_t)(1u + stored_email.bytes % 7u)};
    people_seed_next seed = {.next = person, .done = (uint8_t)(stored_name.bytes % 3u)};
    bench_payload payload = {PEOPLE_REMOVED, &removed, sizeof removed, NULL, 0};
    if (kind == 4) payload = (bench_payload){PEOPLE_REJECTED, &rejected, sizeof rejected, NULL, 0};
    if (kind == 5) payload = (bench_payload){PEOPLE_SEED_NEXT, &seed, sizeof seed, NULL, 0};
    require(people_bench_fold_payload(&payload) == EVTEST_OK);
}

static void stored_record(reader *input) {
    uint8_t kind = next_byte(input) % 6u;
    uint32_t person = make_person(input);
    make_name(&stored_name, input);
    make_email(&stored_email, input);
    if (kind == 0) stored_added(person);
    else if (kind <= 2) stored_text(kind, person);
    else stored_flag(kind, person);
}

static void compare(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(people_bench_count() == expected.count);
    for (uint32_t index = 0; index < expected.count; index++) {
        require(evtest_output(&people_bench_kit()->bench, index, &head, &payload));
        require(head.kind == expected.record[index].kind && head.len == expected.record[index].length);
        require(memcmp(payload, expected.record[index].bytes, head.len) == 0);
    }
}

static call_request make_call(uint8_t variant) {
    call_request call = {.starts = 1, .address = {.system = 1, .slot = 2}};
    call.ticket = (call_ticket){.conn = people_bench_conn(), .person = 1, .tool = 1, .caller = CALL_CALLER_PERSON};
    if (variant == 1) call.ticket.tool = CALL_TOOL_MAX + 1;
    if (variant == 2) call.ticket.caller = 0;
    if (variant == 3) call.address.slot = 0;
    if (variant == 4) call.address.slot = CALL_SLOT_MAX + 1;
    if (variant == 5) call.ticket.caller = CALL_CALLER_LOGGED + 1;
    if (variant == 6) call.address.system = CALL_SYSTEM_MAX + 1;
    if (variant == 7) call.args_bytes = CALL_ARGS_MAX + 1u;
    if (variant == 8) call.address.system = 0;
    return call;
}

static void deliver(uint16_t kind, const void *fixed, uint32_t fixed_bytes, uint32_t tail_bytes) {
    bench_payload payload = {kind, fixed, fixed_bytes, sent, tail_bytes};
    require(people_bench_deliver_payload(&payload) == EVTEST_OK);
    compare();
}

static void run_request(uint8_t operation, reader *input) {
    people_add add = {.call = current.call, .name_bytes = (uint16_t)current.first.bytes, .email_bytes = (uint16_t)current.second.bytes};
    people_update update = {.call = current.call, .person = current.person, .name_bytes = add.name_bytes, .email_bytes = add.email_bytes,
                            .name_given = (uint8_t)(next_byte(input) % 3u), .email_given = (uint8_t)(next_byte(input) % 3u)};
    people_remove remove = {.call = current.call, .person = current.person};
    current.name_given = update.name_given != 0;
    current.email_given = update.email_given != 0;
    if (operation == 0) {
        current.name_given = 0;
        current.email_given = 0;
        people_model_add(&current, &expected);
    }
    if (operation == 0) deliver(PEOPLE_ADD, &add, sizeof add, join(&current.first, &current.second));
    if (operation == 1) {
        model_update(&current, &expected);
        deliver(PEOPLE_UPDATE, &update, sizeof update, join(&current.first, &current.second));
    }
    if (operation == 2) {
        current.name_given = 0;
        current.email_given = 0;
        model_remove(&current, &expected);
        deliver(PEOPLE_REMOVE, &remove, sizeof remove, 0);
    }
}

static direct_sink sink;

static void run_mismatch(reader *input) {
    uint32_t declared = next_byte(input) % 70u;
    uint32_t delta = 1u + next_byte(input) % 3u;
    people_add add = {.call = make_call(0), .name_bytes = (uint16_t)(declared / 2u), .email_bytes = (uint16_t)(declared - declared / 2u)};
    direct_call call = {.kind = PEOPLE_ADD, .payload = &add, .payload_bytes = sizeof add, .tail = sent,
                        .tail_bytes = declared + delta, .people = people_bench_people(), .seed = people_bench_seed()};
    memset(sent, 'a', sizeof sent);
    people_direct_run(&call, &sink);
    require(sink.commits == 2 && sink.kinds[0] == PEOPLE_REJECTED && sink.kinds[1] == PEOPLE_ANSWERED);
    require(sink.bytes[1][offsetof(people_answered, reason)] == PEOPLE_REJECT_BAD_COMMAND);
    call.tail_bytes = declared - delta < declared ? declared - delta : 0u;
    if (declared > 0u && call.tail_bytes < declared) people_direct_run(&call, &sink);
    require(declared == 0u || (sink.commits == 2 && sink.bytes[1][offsetof(people_answered, reason)] == PEOPLE_REJECT_BAD_COMMAND));
}

static void run_ask(void) {
    caller_ask ask = {.conn = people_bench_conn(), .email_bytes = (uint16_t)current.first.bytes,
                      .name_bytes = (uint16_t)current.second.bytes};
    model_ask(&current, people_bench_conn(), &expected);
    deliver(PEOPLE_CALLER_ASK, &ask, sizeof ask, join(&current.first, &current.second));
}

static void run_fact(uint8_t operation) {
    people_added added = {.person = current.person, .name_bytes = (uint16_t)current.first.bytes,
                          .email_bytes = (uint16_t)current.second.bytes};
    people_email_set set = {.person = current.person, .email_bytes = (uint16_t)current.second.bytes};
    people_removed removed = {.person = current.person};
    caller_gone gone = {.person = current.person};
    if (operation == 4) {
        model_added(&current, &expected);
        deliver(PEOPLE_ADDED, &added, sizeof added, join(&current.first, &current.second));
    } else if (operation == 5) {
        model_email_set(&current, &expected);
        deliver(PEOPLE_EMAIL_SET, &set, sizeof set, join(&none, &current.second));
    } else {
        if (removed.person != 0u) (void)people_model_push(&expected, PEOPLE_CALLER_GONE, &gone, sizeof gone);
        deliver(PEOPLE_REMOVED, &removed, sizeof removed, 0);
    }
}

static void run_clock(uint8_t operation) {
    clock_tick tick = {.missed = 0};
    if (operation == 7) {
        require(evtest_kit_start(people_bench_kit(), 2, 7000) == EVTEST_OK);
        model_resend(&current, 0, &expected);
        compare();
        return;
    }
    if (current.seed->done == 0u) model_resend(&current, current.seed->next, &expected);
    deliver(PEOPLE_CLOCK_TICK, &tick, sizeof tick, 0);
}

static void prepare_texts(uint8_t operation, reader *input) {
    memset(&current.first, 0, sizeof current.first);
    memset(&current.second, 0, sizeof current.second);
    if (operation == 6 || operation == 7) return;
    make_name(&current.first, input);
    make_email(&current.second, input);
    if (operation == 5) clip(&current.second, PEOPLE_EMAIL_MAX);
    if (operation != 3) {
        clip_pair(&current.first, &current.second);
        return;
    }
    stored_name = current.first;
    current.first = current.second;
    current.second = stored_name;
}

static void dispatch(uint8_t operation, reader *input) {
    if (operation <= 2) run_request(operation, input);
    else if (operation == 3) run_ask();
    else if (operation <= 5 || operation == 8) run_fact(operation == 8 ? 6 : operation);
    else if (operation == 10) run_mismatch(input);
    else run_clock(operation);
}

static void run_op(reader *input) {
    uint8_t operation = next_byte(input) % OP_KINDS;
    uint8_t broken = next_byte(input) % 16u;
    model_clear(&expected);
    current.people = people_bench_people();
    current.seed = people_bench_seed();
    current.call = make_call(broken < 9u ? broken : 0u);
    current.person = make_person(input);
    prepare_texts(operation, input);
    dispatch(operation, input);
    require(!evtest_kit_spoiled(people_bench_kit()));
    require(evtest_kit_fold_outputs(people_bench_kit()) == EVTEST_OK);
}

static void refold_case(void) {
    static venue_people_people before;
    static people_seed seed_before;
    before = *people_bench_people();
    seed_before = *people_bench_seed();
    require(evtest_kit_refold(people_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, people_bench_people(), sizeof before) == 0);
    require(memcmp(&seed_before, people_bench_seed(), sizeof seed_before) == 0);
}

static venue_people_people preset;

static void preset_people(uint8_t choice) {
    static const uint32_t sizes[] = {0, 0, 3, 64, 65, 127, 128, 128};
    uint32_t size = sizes[choice % 8u];
    memset(&preset, 0, sizeof preset);
    for (uint32_t index = 0; index < size; index++) {
        venue_people_person *person = &preset.person[index];
        person->number = index + 1u;
        person->active = index % 5u != 4u;
        (void)snprintf(person->name, sizeof person->name, "P%u", index + 1u);
        (void)snprintf(person->email, sizeof person->email, "p%u@x.test", index + 1u);
    }
    preset.n_people = size;
    if (choice % 8u == 6u) preset.n_people = PEOPLE_CAP + 1u;
    if (choice % 8u == 7u) preset.n_people = UINT32_MAX;
    require(evtest_kit_preset(people_bench_kit(), "venue.people", &preset, sizeof preset) == EVTEST_OK);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {data, size, 0};
    uint8_t header = next_byte(&input);
    uint32_t stored = next_byte(&input) % (STORED_MAX + 1u);
    require(people_bench_open());
    if ((header & 2u) != 0u) preset_people(next_byte(&input));
    current.people = people_bench_people();
    for (uint32_t index = 0; index < stored; index++) stored_record(&input);
    for (uint32_t index = 0; index <= (header >> 6) % OPS_MAX; index++) run_op(&input);
    if ((header & 1u) != 0u) refold_case();
    return 0;
}
