#include <stdio.h>

#include "tools/parity/cases/d1/d1case_idle.h"

enum { EXIT_FAILED = 1 };

static d1case_idle_work work;

static void show(const char *what, const d1case_idle_figure *figure) {
    static const char *const verdicts[] = {"clean", "CANARY FOUND", "unreadable"};
    printf("%s: %llu bytes, %llu records (%llu of Outside), %llu exchanges, raw %s, lake %s\n", what,
           (unsigned long long)figure->file_bytes, (unsigned long long)figure->records,
           (unsigned long long)figure->outside_records, (unsigned long long)figure->exchanges, verdicts[figure->raw],
           verdicts[figure->lake]);
}

static void save_exchanges(const char *path) {
    core_str_t text = core_buf_str(&work.run.exchanges);
    FILE *stream = path == NULL ? NULL : fopen(path, "wb");
    if (stream == NULL) return;
    if (fwrite(text.ptr, 1, text.len, stream) != text.len) fprintf(stderr, "the exchanges were not all written\n");
    if (fclose(stream) != 0) fprintf(stderr, "the exchanges file did not close\n");
}

static bool measured(const d1case_def *def, const char *what, d1case_idle_figure *figure) {
    d1case_new_rc result = d1case_idle_measure(&work, def, figure);
    if (result != D1CASE_NEW_OK) {
        fprintf(stderr, "the %s failed: %s\n", what, d1case_new_rc_text(result));
        return false;
    }
    show(what, figure);
    return true;
}

int main(int count, char **arguments) {
    d1case_idle_figure with_d1;
    d1case_idle_figure ticks_only;
    if (!measured(&d1case_idle_day, "idle day with D1", &with_d1)) return EXIT_FAILED;
    save_exchanges(count == 2 ? arguments[1] : NULL);
    if (!measured(&d1case_idle_ticks, "idle day without outside services", &ticks_only)) return EXIT_FAILED;
    printf("D1 adds %lld bytes and %lld records a day\n",
           (long long)with_d1.file_bytes - (long long)ticks_only.file_bytes,
           (long long)with_d1.records - (long long)ticks_only.records);
    return 0;
}
