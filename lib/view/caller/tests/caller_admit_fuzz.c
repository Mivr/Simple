#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/caller/caller.h"

enum {
    FUZZ_HEAD_BYTES = 12,
    FUZZ_PARTS = 4,
    FUZZ_NAME_ROOM = 96,
    FUZZ_NAME_MOST = 64,
    FUZZ_COPY_ROOM = 512,
    FUZZ_VERDICTS = 16,
    FUZZ_CASE_BIT = 0x20
};

static const uint8_t fuzz_classes[FUZZ_VERDICTS] = {0, 2, 2, 1, 1, 2, 1, 2, 1, 2, 1, 1, 1, 3, 3, 4};
static const char fuzz_reader_name[] = "Invoice reader";
static char fuzz_name[FUZZ_NAME_ROOM];
static char fuzz_copy[FUZZ_COPY_ROOM];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static char fuzz_lower(char letter) {
    return letter >= 'A' && letter <= 'Z' ? (char)(letter + FUZZ_CASE_BIT) : letter;
}

static bool fuzz_equal(core_str_t left, core_str_t right) {
    if (left.len != right.len) return false;
    for (size_t place = 0; place < left.len; place++) {
        if (fuzz_lower(left.ptr[place]) != fuzz_lower(right.ptr[place])) return false;
    }
    return true;
}

static bool same_span(core_str_t left, core_str_t right) {
    return left.ptr == right.ptr && left.len == right.len;
}

static bool usable(core_str_t email) {
    return email.len >= 1 && email.len <= HTTP_EMAIL_MAX;
}

static void split(const uint8_t *data, size_t size, core_str_t spans[FUZZ_PARTS]) {
    size_t start = FUZZ_HEAD_BYTES;
    for (size_t part = 0; part < FUZZ_PARTS; part++) {
        size_t left = size - start;
        size_t length = part + 1u == FUZZ_PARTS ? left : (size_t)data[FUZZ_PARTS * 2u + part] * 2u;
        if (length > left) length = left;
        spans[part] = (core_str_t){(const char *)data + start, length};
        start += length;
    }
}

static caller_check check_of(const uint8_t *data) {
    caller_check check = {.present = data[0], .checked = data[1], .verdict = data[2], .verdict_class = data[3]};
    check.mode = data[4];
    check.identity = data[5];
    if (data[6] % 2u == 0) check.present = 1;
    if (data[7] % 2u == 0) check.checked = 1;
    if (data[6] % 4u < 2u) check.verdict %= FUZZ_VERDICTS;
    if (data[7] % 4u < 2u) check.verdict_class = check.verdict < FUZZ_VERDICTS ? fuzz_classes[check.verdict] : 1;
    if (data[6] % 8u < 4u) check.mode %= 3u;
    if (data[7] % 8u < 4u) check.identity %= 4u;
    return check;
}

static bool well_formed(const caller_check *check) {
    return check->present == 1 && check->checked == 1 && (check->mode == 1 || check->mode == 2) &&
           check->verdict < FUZZ_VERDICTS && check->verdict_class == fuzz_classes[check->verdict];
}

static void check_enforced_pass(const caller_check *check, const caller_parts *parts, core_str_t service,
                                caller_admission admission) {
    require(check->verdict == 0);
    if (admission.kind == CALLER_ADMIT_SERVICE) {
        require(check->identity == 2 && same_span(admission.email, service) && usable(service));
        require(admission.reader == 1);
        return;
    }
    require(check->identity == 1 && same_span(admission.email, parts->email) && usable(parts->email));
    require(!fuzz_equal(parts->email, service) && admission.reader == 0);
}

static void check_logged_pass(const caller_check *check, const caller_parts *parts, caller_admission admission) {
    core_str_t source = check->verdict == 0 ? parts->email : parts->claim;
    require(admission.kind == CALLER_ADMIT_EMAIL && admission.reader == 0 && check->identity <= 3);
    require(check->verdict != 0 || check->identity == 1);
    require(same_span(admission.email, source) && usable(source));
}

static void check_admission(const caller_check *check, const caller_parts *parts, core_str_t service) {
    caller_admission admission = caller_admit(check, parts, service);
    static const uint8_t zero[6] = {0};
    require(admission.kind <= CALLER_ADMIT_SERVICE && memcmp(admission.reserved, zero, sizeof zero) == 0);
    if (admission.kind != CALLER_ADMIT_EMAIL && admission.kind != CALLER_ADMIT_SERVICE) {
        require(admission.email.len == 0 && admission.reader == 0);
        require((admission.kind == CALLER_ADMIT_FORGED) == (admission.refusal.len == 0));
        return;
    }
    require(well_formed(check) && admission.refusal.len == 0);
    if (check->mode == 1) {
        check_enforced_pass(check, parts, service, admission);
    } else {
        check_logged_pass(check, parts, admission);
    }
}

static void check_without_parts(const caller_check *check, core_str_t service) {
    caller_parts empty = {{NULL, 0}, {NULL, 0}, {NULL, 0}};
    caller_admission given = caller_admit(check, NULL, service);
    caller_admission expected = caller_admit(check, &empty, service);
    require(given.kind == expected.kind && given.reader == expected.reader);
    require(same_span(given.refusal, expected.refusal) && same_span(given.email, expected.email));
    check_admission(check, &empty, service);
}

static core_str_t expected_name(core_str_t email, bool reader) {
    if (reader) return (core_str_t){fuzz_reader_name, sizeof fuzz_reader_name - 1u};
    for (size_t place = email.len; place > 0; place--) {
        if (email.ptr[place - 1u] == '@') return (core_str_t){email.ptr, place - 1u};
    }
    return email;
}

static void check_name(core_str_t email, bool reader, uint8_t room) {
    core_buf_t name;
    size_t capacity = room % FUZZ_NAME_ROOM;
    core_str_t expected = expected_name(email, reader);
    require(core_buf_init(&name, fuzz_name, capacity));
    bool written = caller_name(email, reader, &name);
    bool fits = expected.len <= FUZZ_NAME_MOST && expected.len < capacity;
    require(written == fits || (expected.len == 0 && capacity == 0 && written));
    if (written) {
        require(core_buf_len(&name) == expected.len);
        require(expected.len == 0 || memcmp(fuzz_name, expected.ptr, expected.len) == 0);
    } else {
        require(core_buf_len(&name) == 0);
    }
}

static core_str_t swapped_case(core_str_t text) {
    size_t length = text.len < FUZZ_COPY_ROOM ? text.len : FUZZ_COPY_ROOM;
    for (size_t place = 0; place < length; place++) {
        char letter = text.ptr[place];
        bool ascii = (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z');
        fuzz_copy[place] = ascii ? (char)(letter ^ FUZZ_CASE_BIT) : letter;
    }
    return (core_str_t){fuzz_copy, length};
}

static void check_equality(core_str_t left, core_str_t right) {
    bool forward = caller_email_equal(left, right);
    require(forward == caller_email_equal(right, left));
    require(forward == fuzz_equal(left, right));
    require(caller_email_equal(left, left) && caller_email_equal(right, right));
    require(caller_email_reserved(left, right) == forward);
    core_str_t swapped = swapped_case(left);
    require(caller_email_equal(left, swapped) == (swapped.len == left.len));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t spans[FUZZ_PARTS];
    if (size < FUZZ_HEAD_BYTES) return 0;
    split(data, size, spans);
    caller_check check = check_of(data);
    caller_parts parts = {.kid = spans[0], .email = spans[1], .claim = spans[2]};
    check_admission(&check, &parts, spans[3]);
    check_without_parts(&check, spans[3]);
    check_name(spans[1], data[8] % 2u == 1, data[9]);
    check_name(spans[2], false, data[10]);
    check_equality(spans[1], spans[2]);
    check_equality(spans[1], spans[3]);
    return 0;
}
