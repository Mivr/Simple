#include <string.h>

#include "systems/club/money/ledgertool/src/ledgertool_impl.h"

static const ev_type_t *ledger_row(uint16_t type) {
    size_t at;
    for (at = 0; at < ledger_n_types; at++) {
        if (ledger_types[at].id == type) return &ledger_types[at];
    }
    return NULL;
}

static uint32_t stored_id(const ev_t *fact) {
    ledger_entry_t added;
    ledger_count_t counted;
    ledger_void_t voided;
    if (ev_get(fact, ledger_row(LEDGER_ENTRY_ADDED), &added, sizeof added)) return added.entry;
    if (ev_get(fact, ledger_row(LEDGER_COUNT_RECORDED), &counted, sizeof counted)) return counted.count;
    if (ev_get(fact, ledger_row(LEDGER_ENTRY_VOIDED), &voided, sizeof voided)) return voided.entry;
    return 0;
}

static ledgertool_result_t judge(const ev_t *facts, size_t n_facts, uint16_t expected) {
    ledgertool_result_t result;
    ledger_rejected_t rejected;
    size_t at;
    memset(&result, 0, sizeof result);
    result.outcome = LEDGERTOOL_NOT_RECORDED;
    for (at = 0; at < n_facts; at++) {
        if (facts[at].h.type == expected) {
            result.outcome = LEDGERTOOL_STORED;
            result.id = stored_id(&facts[at]);
            return result;
        }
        if (ev_get(&facts[at], ledger_row(LEDGER_REJECTED), &rejected, sizeof rejected)) {
            result.outcome = LEDGERTOOL_REFUSED;
            result.reason = rejected.reason;
            return result;
        }
    }
    return result;
}

ledgertool_result_t ledgertool_submit(ledgertool_ctx_t *ctx, uint16_t type, const void *payload, size_t bytes,
                                      uint16_t expected) {
    ev_t command;
    size_t n_facts = 0;
    memset(&command, 0, sizeof command);
    if (!ev_put(&command, ledger_row(type), payload, bytes) ||
        club_submit(&ctx->env, &command, ctx->facts, LEDGERTOOL_FACTS_CAP, &n_facts) != CLUB_SUBMIT_OK) {
        n_facts = 0;
    }
    return judge(ctx->facts, n_facts < LEDGERTOOL_FACTS_CAP ? n_facts : LEDGERTOOL_FACTS_CAP, expected);
}

bool ledgertool_send_note(ledgertool_ctx_t *ctx, uint32_t owner, uint8_t field, core_str_t note) {
    size_t n_parts = textparts_count(note), part;
    textparts_part_t made;
    if (note.len > 0 && n_parts == 0) return false;
    for (part = 0; part < n_parts; part++) {
        if (!textparts_make(note, part, &made)) return false;
        club_id_from_u32(made.owner, owner);
        made.field = field;
        if (ledgertool_submit(ctx, LEDGER_PUT_TEXT, &made, sizeof made, LEDGER_TEXT_SET).outcome !=
            LEDGERTOOL_STORED) {
            return false;
        }
    }
    return true;
}

static size_t counts_from(ledgertool_ctx_t *ctx, int32_t night, ledger_count_view_t *out, size_t *matched) {
    return ledger_counts_between(ctx->ledger, night, LEDGER_NIGHT_MAX, 0, out, LEDGERTOOL_COUNTS_COMPARED, matched);
}

void ledgertool_watch_start(ledgertool_ctx_t *ctx, int32_t night, bool compare, ledgertool_watch_t *watch) {
    memset(watch, 0, sizeof *watch);
    watch->compare = compare;
    watch->night = night;
    if (compare) watch->before = counts_from(ctx, night, ctx->counts_before, &watch->matched);
}

static void put_still_stands(core_buf_t *text, const ledgertool_ctx_t *ctx, uint32_t count) {
    const ledger_count_t *recorded = ledger_count(ctx->ledger, count);
    const ledger_record_t *correction = recorded == NULL ? NULL : ledger_entry(ctx->ledger, recorded->correction_entry);
    if (correction == NULL || (correction->flags & LEDGER_FLAG_VOIDED) != 0) return;
    ledgertool_put(text, " Its correction entry ");
    ledgertool_put_u64(text, recorded->correction_entry);
    ledgertool_put(text, " (");
    ledgertool_put_direction(text, correction->direction);
    ledgertool_put(text, " ");
    ledgertool_put_cents(text, correction->amount_cents);
    ledgertool_put(text, ") still stands; void it if the difference is now explained.");
}

static void put_changed(core_buf_t *text, const ledgertool_ctx_t *ctx, const ledger_count_view_t *before,
                        const ledger_count_view_t *after) {
    const ledger_count_t *count = ledger_count(ctx->ledger, after->count);
    if (count == NULL || before->difference_cents == after->difference_cents) return;
    ledgertool_put(text, "Count ");
    ledgertool_put_u64(text, after->count);
    ledgertool_put(text, " of ");
    ledgertool_put_date(text, count->night);
    ledgertool_put(text, ": difference now ");
    ledgertool_put_signed_cents(text, after->difference_cents);
    ledgertool_put(text, " (");
    ledgertool_put_verdict(text, after->difference_cents);
    ledgertool_put(text, "); it was ");
    ledgertool_put_signed_cents(text, before->difference_cents);
    ledgertool_put(text, ".");
    put_still_stands(text, ctx, after->count);
    ledgertool_put(text, "\n");
}

void ledgertool_put_changed_counts(core_buf_t *text, ledgertool_ctx_t *ctx, const ledgertool_watch_t *watch) {
    size_t matched = 0, after, at;
    if (!watch->compare) return;
    after = counts_from(ctx, watch->night, ctx->counts_after, &matched);
    for (at = 0; at < after && at < watch->before; at++) {
        if (ctx->counts_before[at].count == ctx->counts_after[at].count) {
            put_changed(text, ctx, &ctx->counts_before[at], &ctx->counts_after[at]);
        }
    }
    if (watch->matched > LEDGERTOOL_COUNTS_COMPARED || matched > LEDGERTOOL_COUNTS_COMPARED) {
        ledgertool_put_line(text, "Other counts after it may have changed too; see list_cash_counts.");
    }
}

void ledgertool_put_balance_now(core_buf_t *text, const ledgertool_ctx_t *ctx) {
    ledgertool_put(text, "Book balance now: ");
    ledgertool_put_cents(text, ledger_balance(ctx->ledger));
    ledgertool_put_line(text, " EUR.");
}

static bool nearly_full(uint64_t free, uint64_t capacity) {
    return free * 100u < capacity * LEDGERTOOL_NEARLY_FULL_PERCENT;
}

void ledgertool_put_nearly_full(core_buf_t *text, const ledgertool_ctx_t *ctx) {
    ledger_space_t space;
    if (!ledger_space(ctx->ledger, ctx->texts, &space)) return;
    if (!nearly_full(space.entries_free, LEDGER_ENTRIES_CAP) && !nearly_full(space.counts_free, LEDGER_COUNTS_CAP) &&
        !nearly_full(space.voids_free, LEDGER_VOIDS_CAP) && !nearly_full(space.text_free, LEDGER_TEXT_POOL)) {
        return;
    }
    ledgertool_put(text, "Warning: the cash ledger is nearly full: room for ");
    ledgertool_put_u64(text, space.entries_free);
    ledgertool_put(text, " more entries, ");
    ledgertool_put_u64(text, space.counts_free);
    ledgertool_put(text, " counts, ");
    ledgertool_put_u64(text, space.voids_free);
    ledgertool_put(text, " voids and ");
    ledgertool_put_u64(text, space.text_free);
    ledgertool_put_line(text, " bytes of text.");
}

void ledgertool_put_note_warning(core_buf_t *text, bool note_ok) {
    if (note_ok) return;
    ledgertool_put_line(text, "Warning: the note was not recorded completely; the entry stands and shows \"note "
                              "incomplete\".");
}

void ledgertool_put_texts_full(core_buf_t *text, const char *advice) {
    ledgertool_put(text, "Refused: the cash ledger's text space is full; ");
    ledgertool_put(text, advice);
    ledgertool_put_line(text, " Nothing changed.");
}
