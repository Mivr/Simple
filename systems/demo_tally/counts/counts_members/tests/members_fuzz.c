#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/demo_tally/counts/counts_members/tests/members_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { HEADER_BYTES = 2, RECORD_BYTES = 12, RECORD_MAX = 8, LENGTH_KINDS = 11, EMAIL_CAP = CALLER_EMAIL_MAX };

typedef struct {
    uint16_t kind;
    uint32_t fixed_bytes;
    const void *fixed;
} fuzz_fixed;

typedef struct {
    counts_members_book model;
    unsigned char email[EMAIL_CAP];
    uint32_t length;
} fuzz_case;

static const uint32_t email_lengths[LENGTH_KINDS] = {0, 1, 2, 3, 5, 12, 63, 64, 65, 100, EMAIL_CAP};

static void require(bool holds) {
    if (!holds) abort();
}

static unsigned char lower(unsigned char letter) {
    return letter >= 'A' && letter <= 'Z' ? (unsigned char)(letter + ('a' - 'A')) : letter;
}

static bool well_formed(const unsigned char *email, uint32_t length) {
    uint32_t signs = 0;
    uint32_t sign_at = 0;
    if (length < 1u || length > COUNTS_MEMBER_EMAIL_MAX) return false;
    for (uint32_t place = 0; place < length; place++) {
        if (email[place] < 0x21u || email[place] > 0x7Eu) return false;
        if (email[place] == '@') {
            signs++;
            sign_at = place;
        }
    }
    return signs == 1u && sign_at != 0u && sign_at != length - 1u;
}

static bool same_email(const unsigned char *left, uint32_t left_bytes, const unsigned char *right, uint32_t right_bytes) {
    if (left_bytes != right_bytes) return false;
    for (uint32_t place = 0; place < left_bytes; place++)
        if (lower(left[place]) != lower(right[place])) return false;
    return true;
}

static int find_member(const counts_members_book *book, const unsigned char *email, uint32_t length) {
    uint32_t count = book->count < COUNTS_MEMBERS_MAX ? book->count : COUNTS_MEMBERS_MAX;
    for (uint32_t index = 0; index < count; index++) {
        const counts_member *member = &book->members[index];
        if (member->person == 0u || member->email_bytes < 1u || member->email_bytes > COUNTS_MEMBER_EMAIL_MAX) continue;
        if (same_email((const unsigned char *)member->email, member->email_bytes, email, length)) return (int)index;
    }
    return -1;
}

static void model_ignore(counts_members_book *model) {
    if (model->ignored < UINT32_MAX) model->ignored++;
}

static void model_fold(counts_members_book *model, uint32_t person, const unsigned char *email, uint32_t length) {
    int held;
    if (!well_formed(email, length)) {
        model_ignore(model);
        return;
    }
    held = find_member(model, email, length);
    if (held >= 0) {
        if (model->members[held].person != person) model_ignore(model);
        return;
    }
    if (model->count >= COUNTS_MEMBERS_MAX || person != model->count + 1u) {
        model_ignore(model);
        return;
    }
    model->members[model->count].person = person;
    model->members[model->count].email_bytes = (uint16_t)length;
    memcpy(model->members[model->count].email, email, length);
    model->count++;
}

static void fold_both(fuzz_case *current, uint32_t person, const unsigned char *email, uint32_t length) {
    require(members_bench_fold_known(person, email, length, true) == EVTEST_OK);
    model_fold(&current->model, person, email, length);
}

static void make_email(fuzz_case *current, const uint8_t *record) {
    uint32_t length = email_lengths[record[5] % LENGTH_KINDS];
    current->length = length;
    for (uint32_t place = 0; place < length; place++) current->email[place] = (unsigned char)('a' + record[6 + place % 5] % 26);
    if (length >= 3u) current->email[1u + record[11] % (length - 2u)] = '@';
    else if (length > 0u) current->email[0] = '@';
    if (length > 1u && (record[11] >> 6) == 1u) current->email[0] = 0x20;
    if (length > 1u && (record[11] >> 6) == 2u) current->email[length - 1u] = '@';
    if (length > 1u && (record[11] >> 6) == 3u) current->email[1] = 0x7F;
}

static uint32_t record_person(const fuzz_case *current, const uint8_t *record) {
    uint32_t raw;
    memcpy(&raw, record + 1, sizeof raw);
    if (record[0] % 4u == 0u) return current->model.count + 1u;
    if (record[0] % 4u == 1u) return 0;
    if (record[0] % 4u == 2u) return UINT32_MAX;
    return raw;
}

static void fold_record(fuzz_case *current, const uint8_t *record) {
    make_email(current, record);
    fold_both(current, record_person(current, record), current->email, current->length);
}

static void check_book(const fuzz_case *current) {
    require(memcmp(members_bench_book_state(), &current->model, sizeof current->model) == 0);
}

static void expect_output(const fuzz_fixed *fixed, const unsigned char *tail, uint32_t tail_bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(evtest_output(&members_bench_kit()->bench, 0, &head, &payload));
    require(head.kind == fixed->kind && head.len == fixed->fixed_bytes + tail_bytes);
    require(memcmp(payload, fixed->fixed, fixed->fixed_bytes) == 0);
    if (tail_bytes > 0u) require(memcmp(payload + fixed->fixed_bytes, tail, tail_bytes) == 0);
}

static void check_ask_output(const fuzz_case *current, const unsigned char *email, uint32_t length) {
    caller_known known = {.conn = members_bench_conn()};
    caller_refused refused = {.conn = members_bench_conn(), .email_bytes = (uint16_t)length};
    int held = find_member(&current->model, email, length);
    require(evtest_output_count(&members_bench_kit()->bench) == 1);
    if (!well_formed(email, length)) {
        refused.reason = CALLER_BAD_EMAIL;
        expect_output(&(fuzz_fixed){COUNTS_CALLER_REFUSED, sizeof refused, &refused}, email, length);
    } else if (held >= 0) {
        known.person = current->model.members[held].person;
        known.email_bytes = current->model.members[held].email_bytes;
        expect_output(&(fuzz_fixed){COUNTS_CALLER_KNOWN, sizeof known, &known},
                      (const unsigned char *)current->model.members[held].email, known.email_bytes);
    } else if (current->model.count >= COUNTS_MEMBERS_MAX) {
        refused.reason = CALLER_FULL;
        expect_output(&(fuzz_fixed){COUNTS_CALLER_REFUSED, sizeof refused, &refused}, email, length);
    } else {
        known.person = current->model.count + 1u;
        known.email_bytes = (uint16_t)length;
        expect_output(&(fuzz_fixed){COUNTS_CALLER_KNOWN, sizeof known, &known}, email, length);
    }
}

static void ask_case(const fuzz_case *current, const unsigned char *email, uint32_t length) {
    require(members_bench_ask_bytes(email, length, "") == EVTEST_OK);
    check_ask_output(current, email, length);
    check_book(current);
}

static void start_case(fuzz_case *current) {
    caller_known known;
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t sent = 0;
    uint32_t count = current->model.count < COUNTS_MEMBERS_MAX ? current->model.count : COUNTS_MEMBERS_MAX;
    static counts_members_book before;
    before = current->model;
    require(evtest_kit_start(members_bench_kit(), 2, 5000) == EVTEST_OK);
    for (uint32_t index = 0; index < count; index++) {
        const counts_member *member = &before.members[index];
        if (member->person == 0u || member->email_bytes < 1u || member->email_bytes > COUNTS_MEMBER_EMAIL_MAX) continue;
        require(evtest_output(&members_bench_kit()->bench, sent, &head, &payload));
        memcpy(&known, payload, sizeof known);
        require(known.conn == 0u && known.person == member->person && known.email_bytes == member->email_bytes);
        require(memcmp(payload + sizeof known, member->email, member->email_bytes) == 0);
        model_fold(&current->model, member->person, (const unsigned char *)member->email, member->email_bytes);
        sent++;
    }
    require(evtest_output_count(&members_bench_kit()->bench) == sent);
    check_book(current);
}

static void pick_email(fuzz_case *current, const uint8_t *rest, size_t rest_size, uint8_t flags) {
    uint32_t count = current->model.count < COUNTS_MEMBERS_MAX ? current->model.count : COUNTS_MEMBERS_MAX;
    if ((flags & 8u) != 0 && count > 0u) {
        const counts_member *member = &current->model.members[(flags >> 4) % count];
        current->length = member->email_bytes <= EMAIL_CAP ? member->email_bytes : EMAIL_CAP;
        memcpy(current->email, member->email, current->length < COUNTS_MEMBER_EMAIL_MAX ? current->length : COUNTS_MEMBER_EMAIL_MAX);
        if ((flags & 4u) != 0 && current->length > 0u) current->email[0] ^= 0x20u;
        return;
    }
    current->length = (uint32_t)(rest_size < EMAIL_CAP ? rest_size : EMAIL_CAP);
    memcpy(current->email, rest, current->length);
}

static void garbage_case(fuzz_case *current, const uint8_t *rest, size_t rest_size, uint8_t flags) {
    static counts_members_book garbage;
    static const uint32_t counts[] = {COUNTS_MEMBERS_MAX, COUNTS_MEMBERS_MAX - 1u, UINT32_MAX};
    memset(&garbage, 0, sizeof garbage);
    memcpy(&garbage, rest, rest_size < sizeof garbage ? rest_size : sizeof garbage);
    if ((flags >> 2) % 4u != 0u) garbage.count = counts[((flags >> 2) % 4u) - 1u];
    require(evtest_kit_preset(members_bench_kit(), "counts.members", &garbage, sizeof garbage) == EVTEST_OK);
    current->model = garbage;
    check_book(current);
    start_case(current);
    pick_email(current, rest, rest_size, flags);
    ask_case(current, current->email, current->length);
}

static void unlike_case(const uint8_t *rest, size_t rest_size) {
    static members_bench_book out;
    static counts_members_state state;
    static const char tail[] = "a@b.orgabcdefghijklmnop";
    unsigned char payload[CALLER_KNOWN_BYTES + 8] = {0};
    caller_known known = {.conn = 1, .person = 1, .email_bytes = 5};
    ev_head head = {.len = CALLER_KNOWN_BYTES + (uint32_t)(rest_size % 8u), .kind = COUNTS_CALLER_KNOWN, .seq = 1, .time_us = 1};
    uint32_t tail_bytes = (uint32_t)(rest_size % 16u);
    memset(&state, 0, sizeof state);
    memcpy(payload, &known, sizeof known);
    memcpy(payload + sizeof known, tail, 8);
    counts_members_module.selectors[0].folds[0].fold(&state, &head, payload);
    require(head.len - CALLER_KNOWN_BYTES == 5u ? state.book.count == 1u : state.book.count == 0u && state.book.ignored == 1u);
    members_bench_direct(&state.book, tail, tail_bytes, &out);
    require(tail_bytes == 10u ? out.reserves == 1u : out.reserves == 0u);
}

static void run_case(const uint8_t *data, size_t size) {
    static fuzz_case current;
    size_t count = data[1] % (RECORD_MAX + 1u);
    size_t used;
    if (count > (size - HEADER_BYTES) / RECORD_BYTES) count = (size - HEADER_BYTES) / RECORD_BYTES;
    used = HEADER_BYTES + count * RECORD_BYTES;
    memset(&current, 0, sizeof current);
    require(members_bench_open());
    for (size_t index = 0; index < count; index++) fold_record(&current, data + HEADER_BYTES + index * RECORD_BYTES);
    check_book(&current);
    if ((data[0] & 0x40u) != 0 && (data[0] & 3u) == 2u) {
        unlike_case(data + used, size - used);
        return;
    }
    if ((data[0] & 3u) == 3u) {
        garbage_case(&current, data + used, size - used, data[0]);
        return;
    }
    pick_email(&current, data + used, size - used, data[0]);
    if ((data[0] & 3u) == 0u) ask_case(&current, current.email, current.length);
    if ((data[0] & 3u) == 1u) start_case(&current);
    if ((data[0] & 3u) == 2u) fold_both(&current, current.model.count + 1u - (data[0] >> 7), current.email, current.length);
    check_book(&current);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < HEADER_BYTES) return 0;
    run_case(data, size);
    return 0;
}
