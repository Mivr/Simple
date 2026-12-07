#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/venue/people/people_ask/tests/people_ask_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 48, TAIL_CAP = 1024, RAW_CAP = 600 };

enum { VERDICT_GOOD = 0, VERDICT_MISSING, VERDICT_WRONG, VERDICT_LENGTH, VERDICT_BAD };

typedef struct candidate {
    const char *json;
    uint8_t verdict;
    const char *value;
} candidate;

typedef struct fuzz_case {
    call_request call;
    unsigned char tail[TAIL_CAP];
    uint32_t tail_bytes;
    bool stored;
    bool structured;
    bool reversed;
    uint8_t extra;
    const candidate *members[4];
} fuzz_case;

static const char *const member_names[4] = {"include_removed", "person", "name", "email"};

static const candidate flag_picks[] = {
    {NULL, VERDICT_MISSING, ""}, {"true", VERDICT_GOOD, "1"}, {"false", VERDICT_GOOD, "0"},
    {"1", VERDICT_WRONG, ""},    {"\"true\"", VERDICT_WRONG, ""}, {"null", VERDICT_WRONG, ""},
};

static const candidate person_picks[] = {
    {NULL, VERDICT_MISSING, ""},         {"1", VERDICT_GOOD, "1"},          {"4294967295", VERDICT_GOOD, "4294967295"},
    {"128", VERDICT_GOOD, "128"},         {"0", VERDICT_WRONG, ""},          {"4294967296", VERDICT_WRONG, ""},
    {"-1", VERDICT_WRONG, ""},            {"-0", VERDICT_WRONG, ""},         {"1.5", VERDICT_WRONG, ""},
    {"1e2", VERDICT_WRONG, ""},           {"\"1\"", VERDICT_WRONG, ""},      {"null", VERDICT_WRONG, ""},
    {"18446744073709551616", VERDICT_WRONG, ""}, {"[1]", VERDICT_WRONG, ""},
};

static const candidate name_picks[] = {
    {NULL, VERDICT_MISSING, ""},
    {"\"Ana Example\"", VERDICT_GOOD, "Ana Example"},
    {"\" \\tAna\\n\"", VERDICT_GOOD, "Ana"},
    {"\"\\u0414\\u0414\"", VERDICT_GOOD, "ДД"},
    {"\" NNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNN \"", VERDICT_GOOD,
     "NNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNN"},
    {"\"NNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNNN\"", VERDICT_LENGTH, ""},
    {"\"\"", VERDICT_LENGTH, ""},
    {"\" \\r \"", VERDICT_LENGTH, ""},
    {"\"Ana\\u0001\"", VERDICT_BAD, ""},
    {"\"A\\tB\"", VERDICT_BAD, ""},
    {"\"Ana\\u007f\"", VERDICT_BAD, ""},
    {"7", VERDICT_WRONG, ""},
    {"null", VERDICT_WRONG, ""},
    {"[\"Ana\"]", VERDICT_WRONG, ""},
};

static const candidate email_picks[] = {
    {NULL, VERDICT_MISSING, ""},
    {"\"ana@example.com\"", VERDICT_GOOD, "ana@example.com"},
    {"\" ANA@Example.com\\t\"", VERDICT_GOOD, "ANA@Example.com"},
    {"\"\"", VERDICT_GOOD, ""},
    {"\" \\n \"", VERDICT_GOOD, ""},
    {"\"a@b\"", VERDICT_GOOD, "a@b"},
    {"\"eeeeeeeeee@eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee\"", VERDICT_LENGTH, ""},
    {"\"eeeeeeeeee@eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee\"", VERDICT_LENGTH, ""},
    {"\"eeeeeeeeee@eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee\"", VERDICT_GOOD,
     "eeeeeeeeee@eeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeeee"},
    {"\"a\"", VERDICT_BAD, ""},
    {"\"a@\"", VERDICT_BAD, ""},
    {"\"a@@b\"", VERDICT_BAD, ""},
    {"\"m ra@b.c\"", VERDICT_BAD, ""},
    {"\"\\u043c@b.c\"", VERDICT_BAD, ""},
    {"false", VERDICT_WRONG, ""},
    {"null", VERDICT_WRONG, ""},
};

static void require(bool holds) {
    if (!holds) abort();
}

static const candidate *pick(const candidate *table, size_t count, uint8_t selector) {
    return &table[selector % count];
}

static void append_member(char *json, size_t capacity, const char *name, const char *value) {
    size_t length = strlen(json);
    snprintf(json + length, capacity - length, "%s\"%s\":%s", length > 1u ? "," : "", name, value);
}

static void append_members(const fuzz_case *current, char *json, size_t capacity) {
    for (uint32_t step = 0; step < 4u; step++) {
        uint32_t index = current->reversed ? 3u - step : step;
        if (current->members[index]->json != NULL) {
            append_member(json, capacity, member_names[index], current->members[index]->json);
        }
    }
}

static void build_json(fuzz_case *current) {
    static char json[TAIL_CAP];
    snprintf(json, sizeof json, "{");
    if (current->extra == 1u) append_member(json, sizeof json, "x", "1");
    append_members(current, json, sizeof json);
    if (current->extra == 2u) append_member(json, sizeof json, "include_removed ", "[1]");
    snprintf(json + strlen(json), sizeof json - strlen(json), "}");
    current->tail_bytes = (uint32_t)strlen(json);
    memcpy(current->tail, json, current->tail_bytes);
}

static void shape_call(fuzz_case *current, const uint8_t *data, bool forced) {
    memcpy(&current->call, data, sizeof current->call);
    if (forced) {
        current->call.ticket.tool = (uint16_t)(current->call.ticket.tool % 5u);
        current->call.ticket.caller = (uint8_t)(1u + current->call.ticket.caller % 3u);
        current->call.ticket.reserved = 0;
        current->call.address.system = (uint16_t)(1u + current->call.address.system % CALL_SYSTEM_MAX);
        current->call.address.slot = (uint16_t)(1u + current->call.address.slot % CALL_SLOT_MAX);
    }
    if ((data[0] & 0x80u) == 0u || forced) current->call.args_bytes = current->tail_bytes;
}

static void start_members(fuzz_case *current, const uint8_t *data) {
    current->members[0] = pick(flag_picks, sizeof flag_picks / sizeof flag_picks[0], data[1]);
    current->members[1] = pick(person_picks, sizeof person_picks / sizeof person_picks[0], data[2]);
    current->members[2] = pick(name_picks, sizeof name_picks / sizeof name_picks[0], data[3]);
    current->members[3] = pick(email_picks, sizeof email_picks / sizeof email_picks[0], data[4]);
    current->extra = (uint8_t)(data[5] % 3u);
    current->reversed = (data[6] & 1u) != 0u;
}

static void start_case(fuzz_case *current, const uint8_t *data, size_t size) {
    uint8_t flags = data[0];
    size_t rest = size - HEADER_BYTES;
    memset(current, 0, sizeof *current);
    current->stored = (flags & 1u) != 0u;
    current->structured = (flags & 2u) != 0u;
    start_members(current, data);
    if (current->structured) build_json(current);
    else current->tail_bytes = (uint32_t)(rest < RAW_CAP ? rest : RAW_CAP);
    if (!current->structured) memcpy(current->tail, data + HEADER_BYTES, current->tail_bytes);
    shape_call(current, data + 16, (flags & 4u) != 0u || current->structured);
}

static bool values_hold(const call_request *call) {
    return call->ticket.tool <= CALL_TOOL_MAX && call->ticket.caller >= 1u && call->ticket.caller <= 3u &&
           call->address.system >= 1u && call->address.system <= CALL_SYSTEM_MAX && call->address.slot >= 1u &&
           call->address.slot <= CALL_SLOT_MAX && call->args_bytes <= CALL_ARGS_MAX;
}

static bool layout_holds(const fuzz_case *current) {
    return current->call.args_bytes == current->tail_bytes && current->call.ticket.reserved == 0u;
}

typedef struct expectation {
    uint16_t kind;
    const char *text;
    people_answered answered;
    people_update update;
    const char *name;
    const char *email;
} expectation;

static const char *const unknown_texts[PEOPLE_TOOL_COUNT] = {
    "unknown argument; the argument is include_removed", "unknown argument; the arguments are name and email",
    "unknown argument; the arguments are person, name and email", "unknown argument; the argument is person"};

static const char *const known_texts[] = {
    "include_removed must be true or false", "name is required", "name must be a string",
    "name must be 1 to 64 bytes (about 32 Cyrillic letters)", "name must be valid UTF-8 without control characters",
    "email must be a string", "email must be at most 64 bytes",
    "email must look like name@example.com: printable ASCII, no spaces, exactly one @", "person is required",
    "person must be an integer from 1 to 4294967295", "give name, email or both"};

static const char internal_failure[] = "the list of people is not available";

static bool member_known(uint16_t tool, uint32_t member) {
    if (tool == PEOPLE_TOOL_LIST) return member == 0u;
    if (tool == PEOPLE_TOOL_ADD) return member == 2u || member == 3u;
    if (tool == PEOPLE_TOOL_UPDATE) return member >= 1u;
    return member == 1u;
}

static bool unknown_given(const fuzz_case *current, uint16_t tool) {
    if (current->extra != 0u) return true;
    for (uint32_t member = 0; member < 4u; member++) {
        if (current->members[member]->json != NULL && !member_known(tool, member)) return true;
    }
    return false;
}

static const char *name_text(const candidate *name, bool required) {
    static const char *const texts[] = {NULL, "name is required", "name must be a string",
                                        "name must be 1 to 64 bytes (about 32 Cyrillic letters)",
                                        "name must be valid UTF-8 without control characters"};
    if (name->verdict == VERDICT_MISSING && !required) return NULL;
    return texts[name->verdict];
}

static const char *email_text(const candidate *email) {
    static const char *const texts[] = {NULL, NULL, "email must be a string", "email must be at most 64 bytes",
                                        "email must look like name@example.com: printable ASCII, no spaces, exactly one @"};
    return texts[email->verdict];
}

static const char *person_text(const candidate *person) {
    if (person->verdict == VERDICT_MISSING) return "person is required";
    if (person->verdict != VERDICT_GOOD) return "person must be an integer from 1 to 4294967295";
    return NULL;
}

static void expect_list(const fuzz_case *current, expectation *want) {
    const candidate *flag = current->members[0];
    want->kind = PEOPLE_ANSWERED;
    if (flag->verdict == VERDICT_WRONG) {
        want->text = "include_removed must be true or false";
        return;
    }
    want->answered.outcome = PEOPLE_OUTCOME_READ;
    want->answered.include_removed = (uint8_t)(flag->value[0] == '1' ? 1 : 0);
}

static void expect_add(const fuzz_case *current, expectation *want) {
    const char *text = name_text(current->members[2], true);
    if (text == NULL) text = email_text(current->members[3]);
    want->text = text;
    want->kind = text != NULL ? PEOPLE_ANSWERED : PEOPLE_ADD;
    want->name = current->members[2]->value;
    want->email = current->members[3]->value;
}

static void expect_update(const fuzz_case *current, expectation *want) {
    const candidate *name = current->members[2];
    const candidate *email = current->members[3];
    const char *text = person_text(current->members[1]);
    if (text == NULL) text = name_text(name, false);
    if (text == NULL) text = email_text(email);
    if (text == NULL && name->verdict == VERDICT_MISSING && email->verdict == VERDICT_MISSING) {
        text = "give name, email or both";
    }
    want->text = text;
    want->kind = text != NULL ? PEOPLE_ANSWERED : PEOPLE_UPDATE;
    want->update.person = (uint32_t)strtoul(current->members[1]->value, NULL, 10);
    want->update.name_given = (uint8_t)(name->verdict == VERDICT_GOOD ? 1 : 0);
    want->update.email_given = (uint8_t)(email->verdict == VERDICT_GOOD ? 1 : 0);
    want->name = name->value;
    want->email = email->value;
}

static void expect_remove(const fuzz_case *current, expectation *want) {
    want->text = person_text(current->members[1]);
    want->kind = want->text != NULL ? PEOPLE_ANSWERED : PEOPLE_REMOVE;
    want->update.person = (uint32_t)strtoul(current->members[1]->value, NULL, 10);
}

static void expect_case(const fuzz_case *current, expectation *want) {
    uint16_t tool = current->call.ticket.tool;
    memset(want, 0, sizeof *want);
    want->kind = PEOPLE_ANSWERED;
    if (tool >= PEOPLE_TOOL_COUNT) {
        want->answered.outcome = PEOPLE_OUTCOME_REFUSED;
        want->text = internal_failure;
        return;
    }
    if (unknown_given(current, tool)) {
        want->text = unknown_texts[tool];
        return;
    }
    if (tool == PEOPLE_TOOL_LIST) expect_list(current, want);
    if (tool == PEOPLE_TOOL_ADD) expect_add(current, want);
    if (tool == PEOPLE_TOOL_UPDATE) expect_update(current, want);
    if (tool == PEOPLE_TOOL_REMOVE) expect_remove(current, want);
}

typedef struct record_parts {
    const void *fixed;
    uint32_t fixed_bytes;
    const char *first;
    const char *second;
} record_parts;

static void check_bytes(const ev_head *head, const unsigned char *payload, const record_parts *parts) {
    size_t first = strlen(parts->first);
    size_t second = strlen(parts->second);
    require(head->len == parts->fixed_bytes + first + second);
    require(memcmp(payload, parts->fixed, parts->fixed_bytes) == 0);
    require(memcmp(payload + parts->fixed_bytes, parts->first, first) == 0);
    require(memcmp(payload + parts->fixed_bytes + first, parts->second, second) == 0);
}

static void check_answered_model(const fuzz_case *current, const expectation *want, const ev_head *head,
                                 const unsigned char *payload) {
    static people_answered answered;
    record_parts parts = {.fixed = &answered, .fixed_bytes = sizeof answered,
                          .first = want->text != NULL ? want->text : "", .second = ""};
    answered = want->answered;
    answered.call = current->call;
    if (want->text != NULL && answered.outcome == 0u) answered.outcome = PEOPLE_OUTCOME_BAD_ARGUMENTS;
    answered.text_bytes = (uint16_t)strlen(parts.first);
    check_bytes(head, payload, &parts);
}

static void check_request_model(const fuzz_case *current, const expectation *want, const ev_head *head,
                                const unsigned char *payload) {
    static people_add add;
    static people_update update;
    static people_remove removal;
    record_parts parts = {.first = want->name, .second = want->email};
    if (want->kind == PEOPLE_ADD) {
        add = (people_add){.call = current->call, .name_bytes = (uint16_t)strlen(want->name),
                           .email_bytes = (uint16_t)strlen(want->email)};
        parts.fixed = &add;
        parts.fixed_bytes = sizeof add;
    } else if (want->kind == PEOPLE_UPDATE) {
        update = want->update;
        update.call = current->call;
        update.name_bytes = (uint16_t)strlen(want->name);
        update.email_bytes = (uint16_t)strlen(want->email);
        parts.fixed = &update;
        parts.fixed_bytes = sizeof update;
    } else {
        removal = (people_remove){.call = current->call, .person = want->update.person};
        parts = (record_parts){.fixed = &removal, .fixed_bytes = sizeof removal, .first = "", .second = ""};
    }
    check_bytes(head, payload, &parts);
}

static void check_structured(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    static expectation want;
    expect_case(current, &want);
    require(head->kind == want.kind);
    if (want.kind == PEOPLE_ANSWERED) check_answered_model(current, &want, head, payload);
    else check_request_model(current, &want, head, payload);
}

static bool known_text(const unsigned char *text, uint32_t bytes) {
    for (uint32_t index = 0; index < sizeof known_texts / sizeof known_texts[0]; index++) {
        if (strlen(known_texts[index]) == bytes && memcmp(known_texts[index], text, bytes) == 0) return true;
    }
    for (uint32_t index = 0; index < PEOPLE_TOOL_COUNT; index++) {
        if (strlen(unknown_texts[index]) == bytes && memcmp(unknown_texts[index], text, bytes) == 0) return true;
    }
    return false;
}

static void check_raw_outcome(const people_answered *answered, const unsigned char *text) {
    if (answered->outcome == PEOPLE_OUTCOME_READ) {
        require(answered->text_bytes == 0u && answered->include_removed <= 1u);
        return;
    }
    require(answered->include_removed == 0u);
    if (answered->outcome == PEOPLE_OUTCOME_BAD_ARGUMENTS) {
        require(known_text(text, answered->text_bytes));
        return;
    }
    require(answered->outcome == PEOPLE_OUTCOME_REFUSED && answered->text_bytes == strlen(internal_failure));
    require(memcmp(text, internal_failure, answered->text_bytes) == 0);
}

static void check_raw_answered(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    static people_answered answered;
    require(head->len >= sizeof answered);
    memcpy(&answered, payload, sizeof answered);
    require(memcmp(&answered.call, &current->call, sizeof answered.call) == 0);
    require(head->len == sizeof answered + answered.text_bytes);
    require(answered.person == 0u && answered.holder == 0u && answered.reason == 0u && answered.reserved == 0u);
    require(answered.name_given == 0u && answered.email_given == 0u);
    check_raw_outcome(&answered, payload + sizeof answered);
}

static void check_raw_add(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    static people_add add;
    require(current->call.ticket.tool == PEOPLE_TOOL_ADD && head->len >= sizeof add);
    memcpy(&add, payload, sizeof add);
    require(add.name_bytes >= 1u && add.name_bytes <= PEOPLE_NAME_MAX && add.email_bytes <= PEOPLE_EMAIL_MAX);
    require(head->len == sizeof add + add.name_bytes + add.email_bytes && add.reserved == 0u);
}

static void check_raw_update(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    static people_update update;
    require(current->call.ticket.tool == PEOPLE_TOOL_UPDATE && head->len >= sizeof update);
    memcpy(&update, payload, sizeof update);
    require(update.person >= 1u && (update.name_given == 1u || update.email_given == 1u));
    require(update.name_bytes <= PEOPLE_NAME_MAX && update.email_bytes <= PEOPLE_EMAIL_MAX);
    require(head->len == sizeof update + update.name_bytes + update.email_bytes);
    require(update.name_given == 1u ? update.name_bytes >= 1u : update.name_bytes == 0u);
    require(update.email_given == 1u || update.email_bytes == 0u);
}

static void check_raw_remove(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    static people_remove removal;
    require(head->kind == PEOPLE_REMOVE && current->call.ticket.tool == PEOPLE_TOOL_REMOVE);
    require(head->len == sizeof removal);
    memcpy(&removal, payload, sizeof removal);
    require(removal.person >= 1u && removal.reserved == 0u);
}

static void check_raw_request(const fuzz_case *current, const ev_head *head, const unsigned char *payload) {
    require(memcmp(payload, &current->call, sizeof current->call) == 0);
    if (head->kind == PEOPLE_ADD) check_raw_add(current, head, payload);
    else if (head->kind == PEOPLE_UPDATE) check_raw_update(current, head, payload);
    else check_raw_remove(current, head, payload);
}

static void check_output(const fuzz_case *current) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(evtest_output_count(people_ask_bench_get()) == 1);
    require(evtest_output(people_ask_bench_get(), 0, &head, &payload));
    if (current->structured) {
        check_structured(current, &head, payload);
        return;
    }
    if (head.kind == PEOPLE_ANSWERED) check_raw_answered(current, &head, payload);
    else check_raw_request(current, &head, payload);
}

static void run_case(const fuzz_case *current) {
    evtest_rc result = people_ask_bench_send(&current->call, current->tail, current->tail_bytes, current->stored);
    bool values = values_hold(&current->call);
    bool valid = layout_holds(current) && (current->stored || values);
    require(result == (valid ? EVTEST_OK : EVTEST_INVALID));
    if (!valid) return;
    if (!values) {
        require(evtest_output_count(people_ask_bench_get()) == 0);
        return;
    }
    check_output(current);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static fuzz_case current;
    if (size < HEADER_BYTES) return 0;
    require(people_ask_bench_open());
    start_case(&current, data, size);
    run_case(&current);
    return 0;
}
