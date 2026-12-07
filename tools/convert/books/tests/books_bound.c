#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/rawfile/rawfile.h"
#include "tools/convert/books/tests/books_kit.h"

uint64_t convert_books_kit_fuzz_need(void) {
    return (uint64_t)KIT_FUZZ_EVENTS * rawfile_event_bytes(RAWFILE_RECEIVED, KIT_FUZZ_EVENT_BYTES);
}

bool convert_books_kit_fuzz_fits(const convert_report *report, int count) {
    if (report->events + report->deliveries > KIT_FUZZ_EVENTS) return false;
    for (int index = 0; index < count; index++) {
        if (convert_books_kit_records[index].bytes > KIT_FUZZ_EVENT_BYTES) return false;
    }
    return true;
}
