#include <string.h>

#include "lib/fmt/eutime/eutime.h"
#include "systems/club/root/synctool/src/synctool_impl.h"

static const char *const outcome_words[] = {
    [CLUB_NET_REFUSED] = "refused by the outside system",
    [CLUB_NET_UNREACHABLE] = "could not reach the outside system",
    [CLUB_NET_TIMEOUT] = "timed out",
    [CLUB_NET_BAD_ANSWER] = "the answer could not be read",
    [CLUB_NET_TOO_LARGE] = "the answer was too large",
    [CLUB_NET_UNAUTHORIZED] = "the credentials were refused",
    [CLUB_NET_LIMITED] = "the outside system asked to slow down",
    [CLUB_NET_NOT_CONFIGURED] = "not configured",
};

static const int64_t last_shown_utc =
    (int64_t)SYNCTOOL_LAST_DAY * SYNCTOOL_DAY_SECONDS + SYNCTOOL_DAY_SECONDS - 1 - CLUB_UTC_OFFSET_S;

void synctool_put_outcome(core_buf_t *text, uint8_t outcome) {
    size_t n = sizeof outcome_words / sizeof outcome_words[0];
    if (outcome < n && outcome_words[outcome] != NULL) {
        synctool_put(text, outcome_words[outcome]);
        return;
    }
    synctool_put(text, "unknown outcome ");
    core_buf_put_u64(text, outcome);
}

static int64_t shown_utc(int64_t utc) {
    if (utc < 0) return 0;
    if (utc > last_shown_utc) return last_shown_utc;
    return utc;
}

static void put_two_digits(core_buf_t *text, int64_t n) {
    core_buf_put_char(text, (char)('0' + n / 10));
    core_buf_put_char(text, (char)('0' + n % 10));
}

void synctool_put_time(core_buf_t *text, int64_t utc) {
    char day_text[EUTIME_DAY_TEXT_BYTES];
    int64_t at = shown_utc(utc);
    int32_t day = eutime_local_day(at, CLUB_UTC_OFFSET_S);
    int64_t second = at + eutime_offset_s(at, CLUB_UTC_OFFSET_S) - (int64_t)day * SYNCTOOL_DAY_SECONDS;
    size_t n = eutime_day_to_text(day, day_text, sizeof day_text);
    core_buf_put(text, day_text, n);
    core_buf_put_char(text, ' ');
    put_two_digits(text, second / 3600);
    core_buf_put_char(text, ':');
    put_two_digits(text, second / 60 % 60);
}

static void put_pull(core_buf_t *text, int64_t utc) {
    synctool_put(text, ": last successful pull ");
    if (utc == 0) {
        synctool_put(text, "never");
        return;
    }
    synctool_put_time(text, utc);
}

static void put_failure(core_buf_t *text, const club_sync_status_t *st) {
    synctool_put(text, "; last failure ");
    if (st->last_failure_utc == 0 && st->last_outcome != CLUB_NET_NOT_CONFIGURED) {
        synctool_put(text, "none");
        return;
    }
    if (st->last_failure_utc != 0) {
        synctool_put_time(text, st->last_failure_utc);
        synctool_put(text, ": ");
    }
    synctool_put_outcome(text, st->last_outcome);
}

static void put_counts(core_buf_t *text, const club_sync_status_t *st) {
    synctool_put(text, "; waiting changes ");
    core_buf_put_u64(text, st->waiting_changes);
    synctool_put(text, "; failed changes ");
    core_buf_put_u64(text, st->failed_changes);
    if (st->skipped_records == 0) return;
    synctool_put(text, "; skipped records ");
    core_buf_put_u64(text, st->skipped_records);
}

void synctool_put_status_line(core_buf_t *text, const club_env_t *env, const club_adapter_t *adapter) {
    club_sync_status_t st;
    const void *slice = club_slice(env, adapter->sync_slice);
    memset(&st, 0, sizeof st);
    synctool_put(text, adapter->name);
    if (slice == NULL || !adapter->status(slice, &st)) {
        synctool_put(text, ": status unavailable.\n");
        return;
    }
    put_pull(text, st.last_ok_utc);
    put_failure(text, &st);
    put_counts(text, &st);
    synctool_put(text, st.in_flight != 0 ? "; a call is running now.\n" : "; idle.\n");
}
