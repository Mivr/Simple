#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/https/tests/fixture.h"

enum { OPERATIONS_MAX = 5, BODY_MOST = 320, RAW_MOST = 200, SECRET_COUNT = 5, FRAGMENT_COUNT = 10, HOST_COUNT = 3 };

static const char FILE_TEXT[] = "ALPHA_TOKEN=alpha-token-0123456789-wxyz\nALPHA_TOKEN_HOSTS=alpha.example,beta.example\n"
                                "CLIENT_ID=client-one\nCLIENT_ID_HOSTS=alpha.example,beta.example\n"
                                "CLIENT_SECRET=s3cr3t-two-x\nCLIENT_SECRET_HOSTS=alpha.example,beta.example\n"
                                "HEX_KEY=abcdef0123456789abcd\nHEX_KEY_HOSTS=alpha.example,beta.example\n"
                                "DIGIT_ID=987654321098765432\nDIGIT_ID_HOSTS=alpha.example,beta.example\n";

static const char *const SECRET_VALUES[SECRET_COUNT] = {"alpha-token-0123456789-wxyz", "client-one", "s3cr3t-two-x",
                                                        "abcdef0123456789abcd", "987654321098765432"};

static const char *const FRAGMENTS[FRAGMENT_COUNT] = {"alpha-to", "ken-0123", "client-o", "3cr3t-tw", "ABCDEF0123",
                                                      "654321098765", "\\u0061lpha-tok", "{\"access_token\":\"",
                                                      "\",\"msg\":\"", "\",\"n\":12}"};

static const char *const HOSTS[HOST_COUNT] = {"alpha.example", "beta.example", "ALPHA.example"};

typedef struct {
    const uint8_t *data;
    size_t size;
    size_t position;
} fuzz_bytes;

static fx_template path_part;
static fx_template auth_part;
static fx_template capture_part;
static fx_template body_part;
static unsigned char body[BODY_MOST + 32];
static unsigned char raw[RAW_MOST];
static bool prepared;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(fuzz_bytes *bytes) {
    if (bytes->position >= bytes->size) return 0;
    return bytes->data[bytes->position++];
}

static uint32_t next_word(fuzz_bytes *bytes) {
    uint32_t value = 0;
    for (uint32_t index = 0; index < 4; index++) value = value << 8 | next_byte(bytes);
    return value;
}

static core_str_t auth_form(uint8_t choice) {
    fx_template_begin(&auth_part);
    if (choice % 5u == 1u) {
        cred_put_literal(&auth_part.writer, fx_text("Bearer "));
        cred_put_name(&auth_part.writer, CRED_SECRET, fx_text("ALPHA_TOKEN"));
    } else if (choice % 5u == 2u) {
        cred_open(&auth_part.writer, CRED_BASE64, 0);
        cred_open(&auth_part.writer, CRED_GROUP, 0);
        cred_put_name(&auth_part.writer, CRED_SECRET, fx_text("CLIENT_ID"));
        cred_put_name(&auth_part.writer, CRED_SECRET, fx_text("CLIENT_SECRET"));
        cred_close(&auth_part.writer);
        cred_close(&auth_part.writer);
    } else if (choice % 5u == 3u) {
        cred_put_name(&auth_part.writer, CRED_TAKEN, fx_text("access_token"));
    } else if (choice % 5u == 4u) {
        cred_put_name(&auth_part.writer, CRED_SECRET, fx_text("MISSING_KEY"));
    }
    return fx_template_end(&auth_part);
}

static core_str_t capture_rules(uint8_t choice) {
    fx_template_begin(&capture_part);
    if (choice % 2u == 0u) return fx_template_end(&capture_part);
    cred_put_name(&capture_part.writer, CRED_TAKEN, fx_text("access_token"));
    cred_put_plain(&capture_part.writer, CRED_PLAIN_TEXT, 16, fx_text("msg"));
    cred_put_plain(&capture_part.writer, CRED_PLAIN_NUMBER, 1000000, fx_text("n"));
    return fx_template_end(&capture_part);
}

static core_str_t body_form(uint8_t choice) {
    fx_template_begin(&body_part);
    if (choice % 3u == 1u) {
        cred_put_literal(&body_part.writer, fx_text("key="));
        cred_open(&body_part.writer, CRED_PERCENT, 0);
        cred_put_name(&body_part.writer, CRED_SECRET, fx_text("CLIENT_SECRET"));
        cred_close(&body_part.writer);
    } else if (choice % 3u == 2u) {
        cred_put_literal(&body_part.writer, fx_text("{\"id\":\"x\"}"));
    }
    return fx_template_end(&body_part);
}

static fx_call generated(fuzz_bytes *bytes) {
    static const uint32_t answer_most[8] = {0, HTTPS_INLINE_MAX + 100u, 70000, 0, 1, HTTPS_INLINE_MAX, 66000, UINT32_MAX};
    uint8_t shape = next_byte(bytes);
    fx_call call = fx_get(HOSTS[shape % HOST_COUNT], next_word(bytes));
    call.method = fx_text(shape & 0x80u ? "POST" : "GET");
    call.budget_ms = next_word(bytes);
    call.answer_max = answer_most[(shape >> 1) & 7u];
    call.to_blob = (shape & 0x71u) == 0x71u ? 1u : 0u;
    call.auth = auth_form(next_byte(bytes));
    call.capture = capture_rules(next_byte(bytes));
    call.body = body_form(next_byte(bytes));
    if (shape & 0x10u) {
        fx_template_begin(&path_part);
        cred_put_literal(&path_part.writer, fx_text("/v1/"));
        cred_put_name(&path_part.writer, CRED_SECRET, fx_text("DIGIT_ID"));
        call.path = fx_template_end(&path_part);
    }
    return call;
}

static size_t composed(fuzz_bytes *bytes) {
    size_t used = 0;
    uint8_t pieces = next_byte(bytes) % 24u;
    for (uint8_t piece = 0; piece < pieces && used < BODY_MOST; piece++) {
        uint8_t choice = next_byte(bytes);
        const char *fragment = FRAGMENTS[choice % FRAGMENT_COUNT];
        size_t len = strlen(fragment);
        if (choice >= 0xC0u || used + len > BODY_MOST) {
            body[used++] = choice;
            continue;
        }
        memcpy(body + used, fragment, len);
        used += len;
    }
    return used;
}

static void scripted_turn(fuzz_bytes *bytes, bool chosen) {
    uint8_t shape = next_byte(bytes);
    fx_script script = fx_bytes((uint16_t)(next_word(bytes) % 700u), body, 0);
    script.body_len = composed(bytes);
    if (chosen) {
        script.outcome = (https_outcome)(shape % 12u);
        script.exchanged = (uint8_t)(shape >> 4) % 3u;
        script.retry_after_s = next_word(bytes);
        script.claimed_len = (shape & 0x0Cu) == 0x0Cu ? (size_t)next_word(bytes) : 0u;
    }
    script.advance_ms = next_byte(bytes);
    fx_next = script;
    fx_turn();
    require(fx_driver.index.mixed == 0 && fx_driver.index.digits == 0 && fx_driver.index.state == CRED_INDEX_OPEN);
}

static void take_raw(fuzz_bytes *bytes) {
    uint32_t len = next_byte(bytes) % RAW_MOST;
    for (uint32_t index = 0; index < len; index++) raw[index] = next_byte(bytes);
    require(fx_take_bytes(FIRST_REQUEST, raw, len, false));
}

static void apply(fuzz_bytes *bytes) {
    uint8_t operation = next_byte(bytes);
    if (operation % 6u == 0u) {
        fx_call call = generated(bytes);
        require(fx_take(operation & 0x80u ? SECOND_REQUEST : FIRST_REQUEST, &call, (operation & 0x70u) == 0x70u));
    } else if (operation % 6u == 1u) {
        take_raw(bytes);
    } else if (operation % 6u == 2u || operation % 6u == 5u) {
        scripted_turn(bytes, operation % 6u == 2u);
    } else if (operation % 6u == 3u) {
        simclock_advance(&fx_clock, (uint64_t)next_byte(bytes) * 40u);
    } else {
        require(fx_run());
    }
    require(evhost_is_open(&fx_host) && fx_driver.count <= HTTPS_QUEUE);
}

static void check_answer(uint8_t subsystem) {
    const outcall_answered *fixed = fx_answer(subsystem);
    if (fx_books[subsystem].answered == 0) return;
    require(fixed->outcome <= HTTPS_AGAIN && fixed->exchanged <= 1u);
    if (fixed->exchanged == 0) {
        require(fixed->outcome == HTTPS_UNREACHABLE || fixed->outcome == HTTPS_TLS || fixed->outcome == HTTPS_TIMEOUT ||
                fixed->outcome == HTTPS_NO_SECRET || fixed->outcome == HTTPS_BUSY);
    }
    if (fixed->outcome == HTTPS_AGAIN || fixed->outcome == HTTPS_BAD_ANSWER) require(fixed->exchanged == 1u);
}

static void prepare(void) {
    require(fx_start_with(FILE_TEXT));
    fx_save();
    prepared = true;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {.data = data, .size = size, .position = 0};
    if (!prepared) prepare();
    fx_restore();
    for (uint32_t count = 0; count < OPERATIONS_MAX && bytes.position < bytes.size; count++) {
        apply(&bytes);
        check_answer(FIRST);
        check_answer(SECOND);
    }
    require(fx_run() && fx_index_zero() && fx_work_zero());
    for (uint32_t index = 0; index < SECRET_COUNT; index++) require(!fx_stored_holds(fx_text(SECRET_VALUES[index])));
    return 0;
}
