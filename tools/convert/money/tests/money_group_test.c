#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "tools/convert/money/tests/money_kit.h"
#include "tools/convert/money/tests/money_night_fixture.h"

enum { SMALL_GROUP = 512, PERSON = 6, BASE = 1736800000, STEP = 60 };

static void log_fixture(void) {
    static unsigned char payload[FIXTURE_PAYLOAD_BYTES];
    for (uint32_t index = 0; index < FIXTURE_RECORDS; index++) {
        uint16_t type = 0;
        uint32_t bytes = fixture_record(index, &type, payload);
        uint32_t corr = convert_money_kit_log_called(PERSON, BASE + (int64_t)index * STEP);
        convert_money_kit_log(type, corr, payload, bytes);
    }
}

static void t_the_fuzz_group_holds_its_most_events(ctest_t *test) {
    CHECK(test, convert_money_kit_fuzz_need() <= KIT_FUZZ_GROUP_BYTES);
}

static void t_an_output_past_the_bound_is_seen(ctest_t *test) {
    static convert_report report;
    CHECK(test, convert_money_kit_reset());
    log_fixture();
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_OK);
    CHECK(test, convert_money_kit_fuzz_fits(&report, convert_money_kit_direct_read()));
    report.deliveries = KIT_FUZZ_EVENTS + 1u - report.events;
    CHECK(test, !convert_money_kit_fuzz_fits(&report, 0));
    report.deliveries = 0;
    convert_money_kit_records[0].bytes = KIT_FUZZ_EVENT_BYTES + 1u;
    CHECK(test, !convert_money_kit_fuzz_fits(&report, 1));
}

static void t_the_fuzz_group_is_only_for_the_fuzz(ctest_t *test) {
    CHECK(test, convert_money_kit_reset());
    CHECK(test, convert_money_kit_group() > KIT_FUZZ_GROUP_BYTES);
    convert_money_kit_use_group(KIT_FUZZ_GROUP_BYTES);
    CHECK_EQ_U64(test, convert_money_kit_group(), KIT_FUZZ_GROUP_BYTES);
    CHECK(test, convert_money_kit_reset());
    CHECK(test, convert_money_kit_group() > KIT_FUZZ_GROUP_BYTES);
}

static void t_an_output_past_the_group_is_refused(ctest_t *test) {
    static convert_report report;
    CHECK(test, convert_money_kit_reset());
    log_fixture();
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_OK);
    CHECK(test, report.events > 0);
    CHECK(test, convert_money_kit_reset());
    convert_money_kit_use_group(SMALL_GROUP);
    log_fixture();
    CHECK_EQ_I64(test, convert_money_kit_direct_convert(&report), CONVERT_FULL);
}

CTEST_SUITE("money_convert_group", {"the_fuzz_group_holds_its_most_events", t_the_fuzz_group_holds_its_most_events},
            {"an_output_past_the_bound_is_seen", t_an_output_past_the_bound_is_seen},
            {"the_fuzz_group_is_only_for_the_fuzz", t_the_fuzz_group_is_only_for_the_fuzz},
            {"an_output_past_the_group_is_refused", t_an_output_past_the_group_is_refused})
