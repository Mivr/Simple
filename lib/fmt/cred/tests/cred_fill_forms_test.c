#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/cred/tests/credfx.h"
#include "lib/fmt/cred/tests/credidx.h"

enum { TEMPLATE_ROOM = 4096, ANSWER_ROOM = 2 * CRED_BODY_MAX, RANDOM_TEMPLATES = 3000, RANDOM_STEPS = 14, PART_BYTES = 8 };

static const credfx_secret g_secrets[] = {
    {"VIVA_ID", "fake-client-7", "api.example", false},    {"VIVA_SECRET", "n0t-a-real-s3cret", "api.example", false},
    {"access_token", "FakeAccessTok3n-0000", "api.example", true}, {"ICASH_SECRET", "s3cret-fake", "api.example", false},
    {"ICASH_KEY", "api-key fake/1", "api.example", false},  {"ICASH_WH", "wh 42", "api.example", false},
    {"ICASH_USER", "user+7", "api.example", false},         {"D1_TOKEN", "fake-d1-token-0123456789", "api.example", false},
    {"D1_MANAGE", "00112233445566778899aabbccddeeff", "api.example", false},
    {"PLAIN", "Fake/Secret+Value=1", "api.example", false}};
static const credfx_store g_store = {g_secrets, sizeof g_secrets / sizeof g_secrets[0], "api.example"};

static char g_template_room[TEMPLATE_ROOM];
static core_buf_t g_template;
static cred_writer g_writer;
static credfx_filled g_filled;
static credfx_filled g_plain_fill;
static cred_index g_index;
static char g_answer[ANSWER_ROOM];

static void start_writer(void) {
    (void)core_buf_init(&g_template, g_template_room, sizeof g_template_room);
    memset(&g_writer, 0, sizeof g_writer);
    g_writer.out = &g_template;
}

static void literal(const char *text) {
    cred_put_literal(&g_writer, credfx_view(text));
}

static void secret(const char *name) {
    cred_put_name(&g_writer, CRED_SECRET, credfx_view(name));
}

static void close_times(int times) {
    for (int count = 0; count < times; count++) {
        cred_close(&g_writer);
    }
}

static cred_rc fill_forms(credfx_filled *filled, uint32_t *forms, uint32_t most) {
    cred_source source = credfx_source(&g_store);
    credfx_prepare(filled, sizeof filled->storage, most);
    return cred_fill_forms(core_buf_str(&g_template), &source, &filled->filled, forms);
}

static uint32_t forms_of_template(void) {
    uint32_t forms = 0xFFFFFFFFu;
    if (fill_forms(&g_filled, &forms, CRED_BODY_MAX) != CRED_OK) {
        return 0xFFFFFFFFu;
    }
    return forms;
}

static void write_basic(void) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    literal("Basic ");
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    secret("VIVA_ID");
    literal(":");
    secret("VIVA_SECRET");
    close_times(3);
}

static void write_bearer(uint8_t kind, const char *name) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    literal("Bearer ");
    cred_put_name(&g_writer, kind, credfx_view(name));
    cred_close(&g_writer);
}

static void put_signature(void) {
    cred_open(&g_writer, CRED_HEX_UPPER, 0);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    secret("ICASH_SECRET");
    cred_open(&g_writer, CRED_GROUP, 0);
    literal("1764000123");
    secret("ICASH_WH");
    secret("ICASH_KEY");
    close_times(3);
}

static void put_percent(const char *name) {
    cred_open(&g_writer, CRED_PERCENT, 0);
    secret(name);
    cred_close(&g_writer);
}

static void write_icash_body(void) {
    start_writer();
    literal("api_key=");
    put_percent("ICASH_KEY");
    literal("&nonce=1764000123&signature=");
    put_signature();
    literal("&WareHouseID=");
    put_percent("ICASH_WH");
    literal("&UserID=");
    put_percent("ICASH_USER");
}

static void write_manage_token(void) {
    start_writer();
    cred_open(&g_writer, CRED_JSON_STRING, 0);
    cred_open(&g_writer, CRED_BASE64URL, 0);
    cred_open(&g_writer, CRED_TRUNCATE, 18);
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    cred_open(&g_writer, CRED_HEX_DECODE, 0);
    secret("D1_MANAGE");
    cred_close(&g_writer);
    literal("3f2a6c1e-8d4b-4e7a-9c5d-1a2b3c4d5e6f");
    close_times(4);
}

static void write_one(uint8_t kind, uint16_t bytes) {
    start_writer();
    cred_open(&g_writer, kind, bytes);
    secret("PLAIN");
    cred_close(&g_writer);
}

static void t_fill_forms_marks_encoders_not_macs(ctest_t *test) {
    write_basic();
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
    CHECK_EQ_U64(test, g_filled.filled.spans, 2);
    write_bearer(CRED_TAKEN, "access_token");
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
    CHECK_EQ_U64(test, g_filled.filled.spans, 2);
    start_writer();
    put_signature();
    CHECK_EQ_U64(test, forms_of_template(), 0);
    CHECK_EQ_U64(test, g_filled.filled.spans, 1);
    write_icash_body();
    CHECK_EQ_U64(test, forms_of_template(), 0xD);
    CHECK_EQ_U64(test, g_filled.filled.spans, 4);
    write_bearer(CRED_SECRET, "D1_TOKEN");
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
    write_manage_token();
    CHECK_EQ_U64(test, forms_of_template(), 0);
    CHECK_EQ_U64(test, g_filled.filled.spans, 1);
    start_writer();
    literal("no secret at all");
    CHECK_EQ_U64(test, forms_of_template(), 0);
    CHECK_EQ_U64(test, g_filled.filled.spans, 0);
}

static void t_fill_forms_marks_every_encoder_and_truncate(ctest_t *test) {
    static const uint8_t kinds[] = {CRED_BASE64, CRED_BASE64URL, CRED_HEX_UPPER, CRED_JSON_STRING, CRED_PERCENT, CRED_TRUNCATE};
    for (size_t index = 0; index < sizeof kinds; index++) {
        write_one(kinds[index], kinds[index] == CRED_TRUNCATE ? 12 : 0);
        CHECK_EQ_U64(test, forms_of_template(), 0x1);
        CHECK_EQ_U64(test, g_filled.filled.spans, 1);
    }
    start_writer();
    cred_open(&g_writer, CRED_HEX_DECODE, 0);
    secret("D1_MANAGE");
    cred_close(&g_writer);
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
    start_writer();
    secret("PLAIN");
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
}

static void put_mac_of_plain(void) {
    cred_open(&g_writer, CRED_HMAC_SHA256, 0);
    secret("ICASH_SECRET");
    literal("message");
    cred_close(&g_writer);
}

static void t_fill_forms_marks_a_group_beside_a_mac(ctest_t *test) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    put_mac_of_plain();
    secret("PLAIN");
    cred_close(&g_writer);
    CHECK_EQ_U64(test, forms_of_template(), 0x2);
    CHECK_EQ_U64(test, g_filled.filled.spans, 3);
    start_writer();
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    put_mac_of_plain();
    secret("PLAIN");
    close_times(2);
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
    CHECK_EQ_U64(test, g_filled.filled.spans, 1);
    start_writer();
    cred_open(&g_writer, CRED_TRUNCATE, 8);
    put_mac_of_plain();
    cred_close(&g_writer);
    CHECK_EQ_U64(test, forms_of_template(), 0);
    CHECK_EQ_U64(test, g_filled.filled.spans, 1);
}

static core_str_t span_view(uint8_t which) {
    core_str_t output = credfx_output(&g_filled);
    return (core_str_t){output.ptr + g_filled.filled.span_start[which], g_filled.filled.span_bytes[which]};
}

static void index_forms(uint32_t forms) {
    cred_index_wipe(&g_index);
    for (uint8_t which = 0; which < g_filled.filled.spans; which++) {
        if ((forms >> which & 1u) != 0) {
            cred_index_add(&g_index, span_view(which));
        }
    }
    cred_index_seal(&g_index);
}

static bool answer_echoes(core_str_t part) {
    size_t used = 0;
    memcpy(g_answer, "{\"echo\":<", 9);
    used = 9;
    memcpy(g_answer + used, part.ptr, part.len);
    used += part.len;
    memcpy(g_answer + used, ">}", 2);
    return cred_index_finds(&g_index, (core_str_t){g_answer, used + 2});
}

static bool echoed_whole_head_and_tail(core_str_t span) {
    core_str_t head = {span.ptr, CRED_ECHO_DIGITS_MIN};
    core_str_t tail = {span.ptr + span.len - CRED_ECHO_DIGITS_MIN, CRED_ECHO_DIGITS_MIN};
    return answer_echoes(span) && answer_echoes(head) && answer_echoes(tail);
}

static size_t echoed_forms(void) {
    uint32_t forms = forms_of_template();
    size_t found = 0;
    index_forms(forms);
    for (uint8_t which = 0; which < g_filled.filled.spans; which++) {
        core_str_t span = span_view(which);
        if ((forms >> which & 1u) == 0 || span.len < CRED_ECHO_DIGITS_MIN) {
            continue;
        }
        found += echoed_whole_head_and_tail(span) ? 1 : 0;
    }
    return found;
}

static void t_fill_forms_indexes_each_form_as_sent(ctest_t *test) {
    write_basic();
    CHECK_EQ_U64(test, echoed_forms(), 1);
    CHECK(test, !answer_echoes(credfx_view("Basic Zm")));
    CHECK(test, answer_echoes(credfx_view("ZmFrZS1j")));
    write_bearer(CRED_TAKEN, "access_token");
    CHECK_EQ_U64(test, echoed_forms(), 1);
    CHECK(test, !answer_echoes(credfx_view("Bearer F")));
    write_icash_body();
    CHECK_EQ_U64(test, echoed_forms(), 1);
    CHECK(test, answer_echoes(credfx_view("api-key%20fake%2F1")));
    CHECK(test, answer_echoes(credfx_view("user%2B7")));
    CHECK(test, !answer_echoes(credfx_view("wh%2042")));
    CHECK(test, !answer_echoes(span_view(1)));
    write_bearer(CRED_SECRET, "D1_TOKEN");
    CHECK_EQ_U64(test, echoed_forms(), 1);
    write_manage_token();
    CHECK_EQ_U64(test, echoed_forms(), 0);
    CHECK(test, !answer_echoes(span_view(0)));
}

static void t_fill_forms_indexes_every_encoder_form(ctest_t *test) {
    static const uint8_t kinds[] = {CRED_BASE64, CRED_BASE64URL, CRED_HEX_UPPER, CRED_JSON_STRING, CRED_PERCENT, CRED_TRUNCATE};
    static const char *const sent[] = {"RmFrZS9TZWNyZXQrVmFsdWU9MQ==", "RmFrZS9TZWNyZXQrVmFsdWU9MQ",
                                       "46616B652F5365637265742B56616C75653D31", "\"Fake/Secret+Value=1\"",
                                       "Fake%2FSecret%2BValue%3D1", "Fake/Secret+"};
    for (size_t index = 0; index < sizeof kinds; index++) {
        write_one(kinds[index], kinds[index] == CRED_TRUNCATE ? 12 : 0);
        CHECK_EQ_U64(test, echoed_forms(), 1);
        CHECK(test, credfx_output_is(&g_filled, sent[index]));
        CHECK(test, answer_echoes(credfx_view(sent[index])));
    }
    CHECK(test, answer_echoes(credfx_view("Fake/Sec")));
    CHECK(test, !answer_echoes(credfx_view("Fake/Se")));
}

static const uint8_t g_operations[] = {CRED_GROUP,      CRED_HMAC_SHA256, CRED_BASE64,      CRED_BASE64URL, CRED_HEX_DECODE,
                                       CRED_HEX_UPPER, CRED_TRUNCATE,    CRED_JSON_STRING, CRED_PERCENT};
static const char *const g_names[] = {"VIVA_ID", "PLAIN", "D1_MANAGE", "ICASH_WH", "MISSING"};
static const char *const g_literals[] = {"", "x", "Basic ", "00ff", "\xc3"};

static void random_step(uint64_t *state) {
    uint64_t choice = credidx_next(state);
    switch (choice % 8) {
    case 0:
        literal(g_literals[choice / 8 % 5]);
        return;
    case 1:
        secret(g_names[choice / 8 % 5]);
        return;
    case 2:
        cred_put_name(&g_writer, CRED_TAKEN, credfx_view("access_token"));
        return;
    case 3:
        cred_close(&g_writer);
        return;
    default:
        cred_open(&g_writer, g_operations[choice / 8 % 9], (uint16_t)(choice / 128 % 40 + 1));
    }
}

static void random_template(uint64_t *state) {
    start_writer();
    for (size_t step = 0; step < RANDOM_STEPS; step++) {
        random_step(state);
    }
    close_times(CRED_DEPTH);
}

static bool fills_agree(cred_rc forms_rc, uint32_t forms) {
    cred_rc plain_rc = credfx_fill_most(&g_plain_fill, core_buf_str(&g_template), &g_store, CRED_BODY_MAX);
    bool bits_inside = g_filled.filled.spans >= 32 || (forms >> g_filled.filled.spans) == 0;
    return plain_rc == forms_rc && credfx_same_layout(&g_plain_fill, &g_filled) && bits_inside &&
           memcmp(g_plain_fill.storage, g_filled.storage, sizeof g_filled.storage) == 0 && (forms_rc == CRED_OK || forms == 0);
}

static void t_fill_forms_agrees_with_fill(ctest_t *test) {
    uint64_t state = 0x538F;
    size_t agreed = 0;
    size_t marked = 0;
    for (size_t round = 0; round < RANDOM_TEMPLATES; round++) {
        uint32_t forms = 0xFFFFFFFFu;
        cred_rc verdict;
        random_template(&state);
        verdict = fill_forms(&g_filled, &forms, CRED_BODY_MAX);
        agreed += fills_agree(verdict, forms) ? 1 : 0;
        marked += verdict == CRED_OK && forms != 0 ? 1 : 0;
    }
    CHECK_EQ_U64(test, agreed, RANDOM_TEMPLATES);
    CHECK(test, marked > RANDOM_TEMPLATES / 20);
}

static void t_fill_forms_without_a_mask_is_malformed(ctest_t *test) {
    cred_source source = credfx_source(&g_store);
    uint32_t forms = 0xFFFFFFFFu;
    write_basic();
    credfx_prepare(&g_filled, sizeof g_filled.storage, CRED_BODY_MAX);
    CHECK_EQ_U64(test, cred_fill_forms(core_buf_str(&g_template), &source, &g_filled.filled, NULL), CRED_MALFORMED);
    CHECK_EQ_U64(test, g_filled.filled.spans, 0);
    CHECK(test, credfx_zero_after(g_filled.storage, 0, sizeof g_filled.storage));
    CHECK_EQ_U64(test, cred_fill_forms(core_buf_str(&g_template), &source, NULL, &forms), CRED_MALFORMED);
    CHECK_EQ_U64(test, forms, 0);
    start_writer();
    secret("MISSING");
    forms = 0xFFFFFFFFu;
    CHECK_EQ_U64(test, fill_forms(&g_filled, &forms, CRED_BODY_MAX), CRED_NO_SECRET);
    CHECK_EQ_U64(test, forms, 0);
    CHECK_EQ_U64(test, g_filled.filled.spans, 0);
    write_basic();
    forms = 0xFFFFFFFFu;
    CHECK_EQ_U64(test, fill_forms(&g_filled, &forms, 8), CRED_TOO_LONG);
    CHECK_EQ_U64(test, forms, 0);
}

static core_str_t other_identity(const void *context, core_str_t name) {
    (void)context;
    return credfx_view(core_str_eq(name, credfx_view("VIVA_ID")) ? "other-client-9" : "");
}

static void write_identity_basic(void) {
    start_writer();
    cred_open(&g_writer, CRED_GROUP, 0);
    literal("Basic ");
    cred_open(&g_writer, CRED_BASE64, 0);
    cred_open(&g_writer, CRED_GROUP, 0);
    cred_put_name(&g_writer, CRED_IDENTITY, credfx_view("VIVA_ID"));
    literal(":");
    secret("VIVA_SECRET");
    close_times(3);
}

static void t_fill_forms_an_identity_alone_marks_no_form(ctest_t *test) {
    cred_source source = credfx_source(&g_store);
    uint32_t forms = 0xFFFFFFFFu;
    write_bearer(CRED_IDENTITY, "VIVA_ID");
    CHECK_EQ_U64(test, forms_of_template(), 0);
    CHECK_EQ_U64(test, g_filled.filled.spans, 0);
    CHECK(test, credfx_output_is(&g_filled, "Bearer fake-client-7"));
    write_identity_basic();
    CHECK_EQ_U64(test, forms_of_template(), 0x1);
    CHECK_EQ_U64(test, g_filled.filled.spans, 2);
    write_bearer(CRED_IDENTITY, "VIVA_ID");
    source.identity = other_identity;
    credfx_prepare(&g_filled, sizeof g_filled.storage, CRED_BODY_MAX);
    CHECK_EQ_U64(test, cred_fill_forms(core_buf_str(&g_template), &source, &g_filled.filled, &forms), CRED_OK);
    CHECK(test, credfx_output_is(&g_filled, "Bearer other-client-9"));
    write_bearer(CRED_IDENTITY, "MISSING");
    credfx_prepare(&g_filled, sizeof g_filled.storage, CRED_BODY_MAX);
    CHECK_EQ_U64(test, cred_fill_forms(core_buf_str(&g_template), &source, &g_filled.filled, &forms), CRED_NO_SECRET);
}

CTEST_SUITE("cred_fill_forms", {"fill_forms_marks_encoders_not_macs", t_fill_forms_marks_encoders_not_macs},
            {"fill_forms_marks_every_encoder_and_truncate", t_fill_forms_marks_every_encoder_and_truncate},
            {"fill_forms_marks_a_group_beside_a_mac", t_fill_forms_marks_a_group_beside_a_mac},
            {"fill_forms_indexes_each_form_as_sent", t_fill_forms_indexes_each_form_as_sent},
            {"fill_forms_indexes_every_encoder_form", t_fill_forms_indexes_every_encoder_form},
            {"fill_forms_agrees_with_fill", t_fill_forms_agrees_with_fill},
            {"fill_forms_without_a_mask_is_malformed", t_fill_forms_without_a_mask_is_malformed},
            {"fill_forms_an_identity_alone_marks_no_form", t_fill_forms_an_identity_alone_marks_no_form})
