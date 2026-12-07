#include <stddef.h>
#include <string.h>

#include "systems/money/books/ask_match/tests/ask_match_bench.h"

static uint32_t length_of(const char *text) {
    return (uint32_t)(text == NULL ? 0u : strlen(text));
}

static bool closing_is(uint16_t tool, const char *arguments, uint8_t outcome, const char *text) {
    books_answered answered;
    memset(&answered, 0, sizeof answered);
    answered.call = ask_match_ask_bench_call(tool, length_of(arguments));
    answered.outcome = outcome;
    answered.text_bytes = (uint16_t)length_of(text);
    if (ask_match_ask_bench_ask(tool, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &answered, .fixed_bytes = sizeof answered, .tail = text,
                                 .tail_bytes = length_of(text)};
    return ask_bench_only(BOOKS_ANSWERED_MATCH, &record);
}

bool ask_match_ask_bench_refused(uint16_t tool, const char *arguments, const char *text) {
    return closing_is(tool, arguments, BOOKS_OUTCOME_BAD_ARGUMENTS, text);
}

bool ask_match_ask_bench_broken(uint16_t tool, const char *arguments, const char *text) {
    return closing_is(tool, arguments, BOOKS_OUTCOME_BROKEN, text);
}

bool ask_bench_sends_suggest(const char *arguments, const books_suggest *request) {
    books_suggest fixed = *request;
    fixed.call = ask_match_ask_bench_call(ASK_MATCH_SUGGEST, length_of(arguments));
    if (ask_match_ask_bench_ask(ASK_MATCH_SUGGEST, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &fixed, .fixed_bytes = sizeof fixed};
    return ask_bench_only(BOOKS_SUGGEST, &record);
}

bool ask_bench_sends_apply(const char *arguments, int32_t month_day, uint8_t account) {
    books_apply_suggestions fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.call = ask_match_ask_bench_call(ASK_MATCH_APPLY, length_of(arguments));
    fixed.month_day = month_day;
    fixed.account = account;
    if (ask_match_ask_bench_ask(ASK_MATCH_APPLY, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &fixed, .fixed_bytes = sizeof fixed};
    return ask_bench_only(BOOKS_APPLY_SUGGESTIONS, &record);
}

bool ask_bench_sends_match(const char *arguments, const books_match *request, const books_match_member *members,
                           uint8_t count) {
    books_match fixed = *request;
    fixed.call = ask_match_ask_bench_call(ASK_MATCH_MATCH, length_of(arguments));
    fixed.member_count = count;
    if (ask_match_ask_bench_ask(ASK_MATCH_MATCH, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &fixed, .fixed_bytes = sizeof fixed, .tail = members,
                                 .tail_bytes = count * (uint32_t)sizeof *members};
    return ask_bench_only(BOOKS_MATCH, &record);
}

bool ask_bench_sends_unmatch(const char *arguments, uint32_t match, const char *why) {
    books_unmatch fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.call = ask_match_ask_bench_call(ASK_MATCH_UNMATCH, length_of(arguments));
    fixed.match = match;
    fixed.why_len = (uint16_t)length_of(why);
    if (ask_match_ask_bench_ask(ASK_MATCH_UNMATCH, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &fixed, .fixed_bytes = sizeof fixed, .tail = why, .tail_bytes = length_of(why)};
    return ask_bench_only(BOOKS_UNMATCH, &record);
}

bool ask_bench_sends_void(const char *arguments, uint32_t target, uint8_t what, uint8_t reason) {
    books_void fixed;
    memset(&fixed, 0, sizeof fixed);
    fixed.call = ask_match_ask_bench_call(ASK_MATCH_VOID, length_of(arguments));
    fixed.target = target;
    fixed.what = what;
    fixed.reason = reason;
    if (ask_match_ask_bench_ask(ASK_MATCH_VOID, arguments) != EVTEST_OK) return false;
    ask_bench_record record = {.fixed = &fixed, .fixed_bytes = sizeof fixed};
    return ask_bench_only(BOOKS_VOID, &record);
}

books_match ask_bench_match_of(uint8_t reason, uint8_t count) {
    books_match request;
    memset(&request, 0, sizeof request);
    request.reason = reason;
    request.member_count = count;
    return request;
}

books_match_member ask_bench_member(uint8_t kind, uint32_t ref, int64_t amount_cents) {
    books_match_member member;
    memset(&member, 0, sizeof member);
    member.kind = kind;
    member.ref = ref;
    member.amount_cents = amount_cents;
    member.amount_given = amount_cents != 0 ? 1u : 0u;
    return member;
}

static unsigned char *direct_reserve(ev_out *out, uint16_t kind, uint32_t len) {
    ask_bench_book *book = out->host;
    book->reserves++;
    if (len > sizeof book->bytes) return NULL;
    book->reserved_kind = kind;
    book->reserved_bytes = len;
    return book->bytes;
}

static void direct_commit(ev_out *out) {
    ask_bench_book *book = out->host;
    book->commits++;
}

static _Alignas(16) unsigned char direct_scratch[sizeof(ask_match_scratch)];
static uint32_t direct_scratch_bytes;

static void *direct_scratch_of(ev_out *out, uint32_t *bytes) {
    (void)out;
    *bytes = direct_scratch_bytes;
    return direct_scratch_bytes == 0u ? NULL : direct_scratch;
}

static void direct_reads(ev_view_read *reads) {
    ask_bench_images images = ask_match_ask_bench_world();
    reads[0] = (ev_view_read){.state = images.book, .bytes = sizeof(bankbook_book)};
    reads[1] = (ev_view_read){.state = images.matches, .bytes = sizeof(recon_matches)};
    reads[2] = (ev_view_read){.state = images.ledger, .bytes = sizeof(money_ledger_shared_ledger)};
    reads[3] = (ev_view_read){.state = images.invoices, .bytes = sizeof(money_invoices_slice)};
    reads[4] = (ev_view_read){.state = images.bank, .bytes = sizeof(money_bank_bank)};
    reads[5] = (ev_view_read){.state = images.venue, .bytes = sizeof(money_venue_venue)};
}

void ask_match_ask_bench_direct(const ask_bench_scene *scene, const call_request *call, ask_bench_book *book) {
    ev_view_read reads[ASK_BENCH_READS];
    ev_view view = {.reads = reads, .read_count = scene->reads, .tail = scene->tail, .tail_bytes = scene->tail_bytes};
    ev_out out = {.reserve = direct_reserve, .commit = direct_commit, .host = book, .scratch = direct_scratch_of};
    unsigned char payload[CALL_REQUEST_BYTES];
    ev_head head = {.len = CALL_REQUEST_BYTES, .kind = BOOKS_CALL_ASKED, .seq = 1, .time_us = scene->time_us};
    direct_reads(reads);
    memcpy(payload, call, sizeof payload);
    memset(book, 0, sizeof *book);
    memset(direct_scratch, 0, sizeof direct_scratch);
    direct_scratch_bytes = scene->scratch_bytes;
    ask_match_module.handlers[0].handle(&view, &head, payload, &out);
}

bool ask_bench_closed_directly(const ask_bench_book *book, const call_request *call, uint8_t outcome,
                               const char *text) {
    uint32_t length = length_of(text);
    if (book->commits != 1u || book->reserves != 1u || book->reserved_kind != BOOKS_ANSWERED_MATCH) return false;
    if (book->reserved_bytes != sizeof(books_answered) + length) return false;
    if (memcmp(book->bytes, call, sizeof *call) != 0) return false;
    if (book->bytes[offsetof(books_answered, outcome)] != outcome) return false;
    return memcmp(book->bytes + sizeof(books_answered), text, length) == 0;
}
