#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/https/tests/fuzz.h"

enum { BINDINGS_ALL = 0x7FFF, BINDINGS_NONE = 0xFFFF, HOST_BITS = 3, DECIMAL_BYTES = 24 };

fz_model fz_state;

const char *const FZ_SECRET_NAMES[FZ_SECRETS] = {"ALPHA_TOKEN", "CLIENT_ID", "CLIENT_SECRET", "HEX_KEY", "DIGIT_ID"};
const char *const FZ_SECRET_VALUES[FZ_SECRETS] = {"alpha-token-0123456789-wxyz", "client-one", "s3cr3t-two-x",
                                                  "abcdef0123456789abcd", "141421356237"};

static const char *const BOUND_HOSTS[FZ_BOUND_HOSTS] = {"alpha.example", "beta.example", "gamma.example"};

static secrets loaded;
static uint16_t loaded_bindings = BINDINGS_NONE;
static char credentials[FZ_CREDENTIALS_BYTES];

static size_t put_text(size_t used, const char *text) {
    size_t len = strlen(text);
    fz_require(used + len < sizeof credentials);
    memcpy(credentials + used, text, len + 1u);
    return used + len;
}

static size_t put_hosts(size_t used, uint8_t secret, uint8_t mask) {
    bool first = true;
    used = put_text(put_text(used, FZ_SECRET_NAMES[secret]), "_HOSTS=");
    for (uint8_t host = 0; host < FZ_BOUND_HOSTS; host++) {
        if ((mask >> host & 1u) == 0) continue;
        if (!first) used = put_text(used, ",");
        used = put_text(used, BOUND_HOSTS[host]);
        first = false;
    }
    return put_text(used, "\n");
}

static const char *credentials_of(uint16_t bindings) {
    size_t used = 0;
    credentials[0] = '\0';
    for (uint8_t secret = 0; secret < FZ_SECRETS; secret++) {
        uint8_t mask = (uint8_t)(bindings >> (HOST_BITS * secret) & 7u);
        used = put_text(put_text(put_text(used, FZ_SECRET_NAMES[secret]), "="), FZ_SECRET_VALUES[secret]);
        used = put_text(used, "\n");
        if (mask != 0) used = put_hosts(used, secret, mask);
    }
    return credentials;
}

static void load(uint16_t bindings) {
    if (bindings == loaded_bindings) {
        memcpy(&fx_secrets, &loaded, sizeof loaded);
        return;
    }
    fz_require(fx_load(credentials_of(bindings)));
    memcpy(&loaded, &fx_secrets, sizeof loaded);
    loaded_bindings = bindings;
}

static fz_expected *expected_for(uint64_t go_seq, uint8_t subsystem) {
    for (uint32_t index = 0; index < fz_state.expected_count; index++) {
        fz_expected *expected = &fz_state.expected[index];
        if (expected->go_seq == go_seq && expected->subsystem == subsystem) return expected;
    }
    return NULL;
}

static uint8_t number_runs(uint64_t number, uint8_t mask) {
    unsigned char digits[DECIMAL_BYTES];
    size_t start = sizeof digits;
    do {
        digits[--start] = (unsigned char)('0' + number % 10u);
        number /= 10u;
    } while (number > 0 && start > 0);
    return fz_runs(digits + start, sizeof digits - start, mask);
}

static bool plain_numbers_hold(const outcall_answered *fixed, uint8_t mask) {
    for (uint8_t index = 0; index < fixed->plain_count && index < OUTCALL_PLAIN_MAX; index++) {
        if (fixed->plain_state[index] != CRED_PLAIN_GIVEN) continue;
        if (number_runs(fixed->plain_number[index], mask) != 0) return true;
    }
    return false;
}

static bool tail_holds(const outcall_answered *fixed, const unsigned char *tail, size_t len, uint8_t mask) {
    const uint16_t sizes[OUTCALL_PLAIN_MAX] = {fixed->plain_bytes_1, fixed->plain_bytes_2, fixed->plain_bytes_3,
                                               fixed->plain_bytes_4};
    size_t offset = 0;
    if (fixed->plain_count == 0) return fz_runs(tail, len, mask) != 0;
    for (uint8_t index = 0; index < OUTCALL_PLAIN_MAX; index++) {
        fz_require(offset + sizes[index] <= len);
        if (fz_runs(tail + offset, sizes[index], mask) != 0) return true;
        offset += sizes[index];
    }
    return false;
}

static void answer_seen(uint8_t subsystem, const unsigned char *payload, uint32_t len) {
    outcall_answered fixed;
    fz_expected *expected;
    fz_require(len >= OUTCALL_ANSWERED_BYTES);
    memcpy(&fixed, payload, sizeof fixed);
    expected = expected_for(fixed.go_seq, subsystem);
    fz_require(expected != NULL && expected->arrived == 0);
    expected->arrived = 1;
    fz_require(fixed.outcome < 16u && (expected->outcomes >> fixed.outcome & 1u) != 0);
    fz_require(fixed.exchanged == expected->exchanged);
    fz_state.echoed = (uint8_t)(fz_state.echoed | fz_echoes(payload + OUTCALL_ANSWERED_BYTES, len - OUTCALL_ANSWERED_BYTES));
    fz_require(!tail_holds(&fixed, payload + OUTCALL_ANSWERED_BYTES, len - OUTCALL_ANSWERED_BYTES, expected->held));
    fz_require(!plain_numbers_hold(&fixed, expected->held));
    fz_require(fixed.in_blob == 0 || fixed.outcome != HTTPS_ANSWERED || expected->body_held == 0);
}

void fz_prepare(void) {
    fx_transport_set(fz_transport());
    fx_on_answer = answer_seen;
    fz_require(fx_start_with(credentials_of(BINDINGS_ALL)));
    https_fx_save();
}

void fz_begin(uint16_t bindings) {
    memset(&fz_state, 0, sizeof fz_state);
    fz_state.next_seq = 1;
    bindings &= BINDINGS_ALL;
    for (uint8_t secret = 0; secret < FZ_SECRETS; secret++) {
        fz_state.bound[secret] = (uint8_t)(bindings >> (HOST_BITS * secret) & 7u);
    }
    https_fx_restore();
    load(bindings);
    memset(&fz_wire, 0, sizeof fz_wire);
}

uint8_t fz_host_index(core_str_t host) {
    for (uint8_t index = 0; index < FZ_BOUND_HOSTS; index++) {
        const char *bound = BOUND_HOSTS[index];
        bool same = host.len == strlen(bound);
        for (size_t offset = 0; same && offset < host.len; offset++) {
            char letter = host.ptr[offset];
            if (letter >= 'A' && letter <= 'Z') letter = (char)(letter - 'A' + 'a');
            same = letter == bound[offset];
        }
        if (same) return index;
    }
    return FZ_NO_HOST;
}

uint8_t fz_held(uint8_t host) {
    uint8_t mask = 0;
    for (uint8_t secret = 0; secret < FZ_SECRETS && host < FZ_BOUND_HOSTS; secret++) {
        if ((fz_state.bound[secret] >> host & 1u) != 0) mask = (uint8_t)(mask | 1u << secret);
    }
    return mask;
}

static unsigned char folded(unsigned char byte) {
    return byte >= 'A' && byte <= 'F' ? (unsigned char)(byte - 'A' + 'a') : byte;
}

static bool run_qualifies(const unsigned char *run, size_t len) {
    bool digits = true;
    bool hexes = true;
    for (size_t offset = 0; offset < len; offset++) {
        unsigned char symbol = folded(run[offset]);
        digits = digits && symbol >= '0' && symbol <= '9';
        hexes = hexes && ((symbol >= '0' && symbol <= '9') || (symbol >= 'a' && symbol <= 'f'));
    }
    if (digits) return len >= CRED_ECHO_DIGITS_MIN;
    return len >= (hexes ? CRED_ECHO_HEX_MIN : CRED_ECHO_MIN);
}

static bool shares_from(const unsigned char *text, size_t text_len, const unsigned char *value, size_t value_len) {
    size_t common = 0;
    while (common < text_len && common < value_len && folded(text[common]) == folded(value[common])) common++;
    for (size_t len = CRED_ECHO_MIN; len <= common; len++) {
        if (run_qualifies(value, len)) return true;
    }
    return false;
}

static bool shares_run(const unsigned char *text, size_t len, const char *value) {
    size_t value_len = strlen(value);
    for (size_t start = 0; start + CRED_ECHO_MIN <= len; start++) {
        for (size_t from = 0; from + CRED_ECHO_MIN <= value_len; from++) {
            if (shares_from(text + start, len - start, (const unsigned char *)value + from, value_len - from)) return true;
        }
    }
    return false;
}

uint8_t fz_runs(const unsigned char *bytes, size_t len, uint8_t secrets_mask) {
    uint8_t found = 0;
    for (uint8_t secret = 0; secret < FZ_SECRETS && len > 0; secret++) {
        if ((secrets_mask >> secret & 1u) == 0) continue;
        if (shares_run(bytes, len, FZ_SECRET_VALUES[secret])) found = (uint8_t)(found | 1u << secret);
    }
    return found;
}

uint8_t fz_echoes(const unsigned char *bytes, size_t len) {
    uint8_t found = 0;
    for (uint8_t secret = 0; secret < FZ_SECRETS && len > 0; secret++) {
        if (fx_holds_run(bytes, len, https_fx_text(FZ_SECRET_VALUES[secret]))) found = (uint8_t)(found | 1u << secret);
    }
    return found;
}

void fz_expect(const fz_queued *entry, uint16_t outcomes, uint8_t exchanged, uint8_t body_held) {
    fz_expected *expected;
    fz_require(fz_state.expected_count < FZ_EXPECTED);
    expected = &fz_state.expected[fz_state.expected_count++];
    memset(expected, 0, sizeof *expected);
    expected->go_seq = entry->go_seq;
    expected->subsystem = entry->subsystem;
    expected->outcomes = outcomes;
    expected->exchanged = exchanged;
    expected->held = fz_held(entry->host);
    expected->body_held = body_held;
}

void fz_queue_push(const fz_queued *entry) {
    fz_require(fz_state.count < HTTPS_QUEUE);
    fz_state.queue[(fz_state.first + fz_state.count) % HTTPS_QUEUE] = *entry;
    fz_state.count++;
}

fz_queued fz_queue_pop(void) {
    fz_queued entry = fz_state.queue[fz_state.first];
    fz_require(fz_state.count > 0);
    fz_state.first = (fz_state.first + 1u) % HTTPS_QUEUE;
    fz_state.count--;
    return entry;
}

void fz_end(void) {
    for (uint32_t index = 0; index < fz_state.expected_count; index++) fz_require(fz_state.expected[index].arrived != 0);
    for (uint8_t secret = 0; secret < FZ_SECRETS; secret++) {
        if ((fz_state.echoed >> secret & 1u) != 0) continue;
        fz_require(!fx_stored_holds(https_fx_text(FZ_SECRET_VALUES[secret])));
    }
    fz_require(fx_driver.count == fz_state.count && fx_index_zero() && fx_work_zero());
}
