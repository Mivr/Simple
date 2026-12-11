#include <string.h>

#include "systems/club/notify/alerts/alerts.h"
#include "tools/parity/cases/money/mocase_walk.h"

enum { BYTE_BITS = 8, SUBJECT_WIDTH = 4 };

static const char *const receipt_nights[] = {
    "2026-11-20",
    "2026-11-21",
    "2026-11-22",
    "2026-11-23",
    "2026-11-24",
    "2026-11-25",
    "2026-11-26",
    "2026-11-27",
    "2026-12-01",
    "2026-12-02",
    "2026-12-03",
    "2026-12-04",
    "2026-12-05",
    "2026-12-06",
    "2026-12-07",
    "2026-12-08",
};

static bool fill_notice(notify_opened_t *opened, const char *date) {
    mocase_date_time raised = {"2026-12-01", 6, 0};
    int32_t night = 0;
    char title[NOTIFY_TITLE_BYTES + 1];
    if (!mocase_day_of(date, &night)) {
        return false;
    }
    memset(opened, 0, sizeof *opened);
    for (uint8_t index = 0; index < SUBJECT_WIDTH; index++) {
        opened->subject[index] = (uint8_t)((uint32_t)night >> (BYTE_BITS * index));
    }
    memset(title, 0, sizeof title);
    memcpy(title, "Staffing ", 9);
    memcpy(title + 9, date, strlen(date));
    memcpy(opened->title, title, NOTIFY_TITLE_BYTES);
    opened->night = night;
    opened->kind = NOTIFY_KIND_COVERAGE;
    opened->raised_utc = mocase_local_utc(&raised);
    return true;
}

bool mocase_walk_notices(const mocase_sink *sink) {
    for (size_t index = 0; index < sizeof receipt_nights / sizeof receipt_nights[0]; index++) {
        notify_opened_t opened;
        mocase_kind kind = mocase_kind_of(notify_types, notify_n_types, NOTIFY_OPENED);
        if (!fill_notice(&opened, receipt_nights[index])) {
            return false;
        }
        if (!mocase_put_row(sink, &kind, &opened, sizeof opened)) {
            return false;
        }
    }
    return true;
}
