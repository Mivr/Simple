#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/venue/people/people_view/tests/people_view_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, TAIL_CAP = 300, MODEL_CAP = 40000, PERSONS = 6, TEXT_POOL = 8 };

typedef struct fuzz_case {
    people_answered answered;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool agree;
    bool reserved_set;
} fuzz_case;

typedef struct model {
    char text[MODEL_CAP];
    size_t used;
    bool is_error;
} model;

static const char *const pool[TEXT_POOL] = {
    "", "Ana Example", "ana@example.com", "\xD0\x98\xD0\xB2\xD0\xB0\xD0\xBD", "\x01\x7f\xff;x",
    "NNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNN",
    "eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee", "a b"};

static const uint32_t counts[] = {0, 1, 2, 3, 4, 5, 6, 128, 129, UINT32_MAX};
static const uint32_t persons[] = {0, 1, 2, 3, 6, 7, 127, 128, 129, UINT32_MAX};

static void require(bool holds) {
    if (!holds) abort();
}

static void put(model *out, const char *bytes, size_t length) {
    require(out->used + length < MODEL_CAP);
    if (length > 0) memcpy(out->text + out->used, bytes, length);
    out->used += length;
}

static void put_text(model *out, const char *text) {
    put(out, text, strlen(text));
}

static void put_number(model *out, uint64_t value) {
    char digits[24];
    size_t length = 0;
    do {
        digits[length++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value > 0u);
    while (length > 0u) put(out, &digits[--length], 1);
}

static size_t field_length(const char *field, size_t capacity) {
    const char *end = memchr(field, 0, capacity);
    return end == NULL ? capacity : (size_t)(end - field);
}

static uint32_t last_person(const venue_people_people *state) {
    return state->n_people < PEOPLE_CAP ? state->n_people : PEOPLE_CAP;
}

static void put_person(model *out, const venue_people_people *state, uint32_t person) {
    const venue_people_person *record;
    if (person < 1u || person > last_person(state)) return;
    record = &state->person[person - 1u];
    put_text(out, "person ");
    put_number(out, person);
    put_text(out, ": ");
    put(out, record->name, field_length(record->name, sizeof record->name));
    if (field_length(record->email, sizeof record->email) > 0u) {
        put_text(out, "; email ");
        put(out, record->email, field_length(record->email, sizeof record->email));
    } else {
        put_text(out, "; no email");
    }
    put_text(out, record->active != 0u ? "; active\n" : "; removed\n");
}

static void put_list(model *out, const venue_people_people *state, bool all) {
    uint32_t active = 0;
    for (uint32_t person = 1; person <= last_person(state); person++) active += state->person[person - 1u].active != 0u ? 1u : 0u;
    if (all) {
        put_text(out, "People: ");
        put_number(out, last_person(state));
        put_text(out, " (");
        put_number(out, active);
        put_text(out, " active, ");
        put_number(out, last_person(state) - active);
        put_text(out, " removed).\n");
    } else {
        put_text(out, "Active people: ");
        put_number(out, active);
        put_text(out, ".\n");
    }
    for (uint32_t person = 1; person <= last_person(state); person++) {
        if (all || state->person[person - 1u].active != 0u) put_person(out, state, person);
    }
}

static void model_broken(model *out, uint16_t tool) {
    out->used = 0;
    out->is_error = true;
    put_text(out, tool == PEOPLE_TOOL_LIST ? "the list of people is not available" : "the change could not be recorded");
}

static void model_refusal_person(model *out, const fuzz_case *current, const venue_people_people *state) {
    const people_answered *answered = &current->answered;
    if (answered->reason == PEOPLE_REJECT_NO_PERSON) {
        put_text(out, "Refused: there is no person ");
        put_number(out, answered->person);
        put_text(out, ".\n");
    } else if (answered->reason == PEOPLE_REJECT_REMOVED) {
        put_text(out, "Refused: person ");
        put_number(out, answered->person);
        put_text(out, " is removed and cannot be changed.\n");
        put_person(out, state, answered->person);
    } else {
        put_text(out, "Refused: the email ");
        put(out, (const char *)current->tail, current->tail_bytes);
        put_text(out, " already belongs to person ");
        put_number(out, answered->holder);
        put_text(out, ".\n");
        put_person(out, state, answered->holder);
    }
}

static void model_refusal(model *out, const fuzz_case *current, const venue_people_people *state) {
    uint8_t reason = current->answered.reason;
    out->is_error = true;
    if (reason == 0u && current->tail_bytes == 0u) {
        model_broken(out, current->answered.call.ticket.tool);
    } else if (reason == 0u) {
        put(out, (const char *)current->tail, current->tail_bytes);
    } else if (reason == PEOPLE_REJECT_FULL) {
        put_text(out, "Refused: the list of people is full (128 people, removed ones included).\n");
    } else if (reason == PEOPLE_REJECT_BAD_NAME) {
        put_text(out, "Refused: the name is not valid.\n");
    } else if (reason == PEOPLE_REJECT_BAD_EMAIL) {
        put_text(out, "Refused: the email is not valid.\n");
    } else if (reason == PEOPLE_REJECT_NO_PERSON || reason == PEOPLE_REJECT_REMOVED || reason == PEOPLE_REJECT_EMAIL_TAKEN) {
        model_refusal_person(out, current, state);
    } else {
        put_text(out, "Refused: the change was not understood.\n");
    }
}

static void model_change(model *out, const people_answered *answered, const venue_people_people *state) {
    static const char *const heads[PEOPLE_TOOL_COUNT][2] = {
        {NULL, NULL}, {"Added.\n", NULL}, {"Updated.\n", "No change.\n"}, {"Removed.\n", "Already removed.\n"}};
    const char *head = NULL;
    if (answered->outcome == PEOPLE_OUTCOME_CHANGED) head = heads[answered->call.ticket.tool][0];
    if (answered->outcome == PEOPLE_OUTCOME_UNCHANGED) head = heads[answered->call.ticket.tool][1];
    if (head == NULL || (answered->call.ticket.tool == PEOPLE_TOOL_ADD && answered->person == 0u)) {
        model_broken(out, answered->call.ticket.tool);
    } else {
        put_text(out, head);
        put_person(out, state, answered->person);
    }
}

static void model_write(model *out, const fuzz_case *current, const venue_people_people *state) {
    const people_answered *answered = &current->answered;
    if (answered->call.ticket.tool == PEOPLE_TOOL_LIST && answered->outcome != PEOPLE_OUTCOME_READ) {
        model_broken(out, PEOPLE_TOOL_LIST);
    } else if (answered->call.ticket.tool == PEOPLE_TOOL_LIST) {
        put_list(out, state, answered->include_removed != 0u);
    } else if (answered->outcome == PEOPLE_OUTCOME_REFUSED) {
        model_refusal(out, current, state);
    } else {
        model_change(out, answered, state);
    }
}

static void model_text(model *out, const fuzz_case *current, const venue_people_people *state) {
    const people_answered *answered = &current->answered;
    memset(out, 0, sizeof *out);
    if (!current->agree || answered->call.ticket.tool >= PEOPLE_TOOL_COUNT) {
        model_broken(out, answered->call.ticket.tool);
    } else if (answered->outcome == PEOPLE_OUTCOME_BAD_ARGUMENTS) {
        out->is_error = true;
        put(out, (const char *)current->tail, current->tail_bytes);
    } else {
        model_write(out, current, state);
    }
}

static void start_state(const uint8_t *data) {
    require(people_view_bench_open());
    for (uint32_t index = 0; index < PERSONS; index++) {
        const uint8_t *chunk = data + 24 + index * 4u;
        view_bench_person(index + 1u, pool[chunk[0] % TEXT_POOL], pool[chunk[1] % TEXT_POOL], (chunk[2] & 1u) != 0u);
    }
    view_bench_stored_count(counts[data[22] % (sizeof counts / sizeof counts[0])]);
    require(view_bench_publish() == EVTEST_OK);
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    current->answered = people_view_bench_answered(data[0] % 6u, data[1], persons[data[2] % (sizeof persons / sizeof persons[0])]);
    if ((data[3] & 7u) == 0u) current->answered.call.ticket.tool = data[4];
    current->answered.holder = persons[data[5] % (sizeof persons / sizeof persons[0])];
    current->answered.reason = data[6];
    current->answered.include_removed = data[7];
    current->answered.name_given = data[8];
    current->answered.email_given = data[9];
    current->tail_bytes = (uint32_t)(rest < TAIL_CAP ? rest : TAIL_CAP);
    memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    current->agree = (data[10] & 1u) == 0u;
    current->answered.text_bytes = current->agree ? (uint16_t)current->tail_bytes : (uint16_t)(data[11] | (data[12] << 8));
    if (current->answered.text_bytes == current->tail_bytes) current->agree = true;
    current->reserved_set = (data[10] & 2u) != 0u;
    if (current->reserved_set) current->answered.reserved = 1;
    start_state(data);
}

static bool reply_agrees(const fuzz_case *current, const unsigned char *payload, uint32_t bytes) {
    static model expected;
    view_bench_reply reply = {0};
    model_text(&expected, current, view_bench_staged());
    reply.is_error = expected.is_error;
    return view_bench_payload_sized(payload, bytes, &reply, (core_str_t){.ptr = expected.text, .len = expected.used});
}

static void check_direct(const fuzz_case *current) {
    static view_bench_book book;
    view_bench_direct(&current->answered, (const char *)current->tail, current->tail_bytes, &book);
    require(book.reserves == 1u && book.commits == 1u && book.reserved_kind == PEOPLE_CALL_REPLY);
    require(reply_agrees(current, book.bytes, book.reserved_bytes));
}

static void check_kit(const fuzz_case *current) {
    ev_head head;
    const unsigned char *payload = NULL;
    evtest_rc result = view_bench_deliver_bytes(&current->answered, current->tail, current->tail_bytes);
    if (current->reserved_set) {
        require(result == EVTEST_INVALID && evtest_output_count(people_view_bench_get()) == 0u);
        return;
    }
    require(result == EVTEST_OK && evtest_output_count(people_view_bench_get()) == 1u);
    require(evtest_output(people_view_bench_get(), 0, &head, &payload) && head.kind == PEOPLE_CALL_REPLY);
    require(reply_agrees(current, payload, head.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    start_case(&current, data, size);
    check_direct(&current);
    if (current.agree) check_kit(&current);
    return 0;
}
