#include <stdio.h>

#include "tools/parity/cases/icash/iccase_idle.h"

enum { EXIT_FAILED = 1 };

static iccase_idle_work work;

static void show(const char *what, const iccase_idle_figure *figure) {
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

int main(int count, char **arguments) {
    iccase_idle_figure with_icash;
    iccase_idle_figure ticks_only;
    iccase_new_rc result = iccase_idle_measure(&work, &iccase_idle_day, &with_icash);
    if (result != ICCASE_NEW_OK) {
        fprintf(stderr, "the idle day with iCash failed: %s\n", iccase_new_rc_text(result));
        return EXIT_FAILED;
    }
    show("idle day with iCash", &with_icash);
    save_exchanges(count == 2 ? arguments[1] : NULL);
    result = iccase_idle_measure(&work, &iccase_idle_ticks, &ticks_only);
    if (result != ICCASE_NEW_OK) {
        fprintf(stderr, "the idle day without outside services failed: %s\n", iccase_new_rc_text(result));
        return EXIT_FAILED;
    }
    show("idle day without outside services", &ticks_only);
    printf("iCash adds %lld bytes and %lld records a day\n",
           (long long)with_icash.file_bytes - (long long)ticks_only.file_bytes,
           (long long)with_icash.records - (long long)ticks_only.records);
    return 0;
}
