#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/rt/evtest/evtest.h"
#include "lib/view/rows/rows.h"
#include "systems/venue/staff/ask_labour/ask_labour.h"
#include "systems/venue/staff/shifts/tests/shifts_calendar.h"
#include "systems/venue/staff/view_records/tests/view_records_bench.h"

enum {
    CHAIN_AREA_BYTES = 1048576,
    CHAIN_STEP_BYTES = 262144,
    CHAIN_JOURNAL_BYTES = 4194304,
    CHAIN_SENT_BYTES = 4096,
    CHAIN_SCRATCH_BYTES = sizeof(ask_labour_scratch) > sizeof(view_records_scratch) ? sizeof(ask_labour_scratch)
                                                                                    : sizeof(view_records_scratch),
    MICROSECONDS = 1000000
};

static shifts_calendar_foreign calendar_foreign;

static const uint64_t chain_conn = 0x5566778899AABBCCu;

static _Alignas(8) unsigned char area[CHAIN_AREA_BYTES];
static _Alignas(8) unsigned char journal[CHAIN_JOURNAL_BYTES];
static _Alignas(8) unsigned char scratch[CHAIN_SCRATCH_BYTES];
static _Alignas(8) unsigned char sent[CHAIN_SENT_BYTES];
static char rendered[ROWS_TEXT_MAX + 1];
static contracts_state book_state;
static shifts_state roster_state;
static venue_calendar_state calendar_shared;
static venue_people_state people_shared;
static evtest_kit kit;

static const ev_selector calendar_selectors[] = {
    {.name = "venue.calendar", .offset = 0, .bytes = sizeof(venue_calendar_calendar)},
};

static const ev_selector people_selectors[] = {
    {.name = "venue.people", .offset = 0, .bytes = sizeof(venue_people_people)},
};

static const ev_module calendar_stand_in = {.name = "venue.calendar", .selectors = calendar_selectors,
                                            .selector_count = 1, .state_bytes = sizeof(venue_calendar_state)};

static const ev_module people_stand_in = {.name = "venue.people", .selectors = people_selectors, .selector_count = 1,
                                          .state_bytes = sizeof(venue_people_state)};

static const ev_instance shared[] = {
    {.module = &calendar_stand_in, .state = &calendar_shared, .state_bytes = sizeof calendar_shared},
    {.module = &people_stand_in, .state = &people_shared, .state_bytes = sizeof people_shared},
};

static const ev_instance instances[] = {
    {.module = &contracts_module, .state = &book_state, .state_bytes = sizeof book_state},
    {.module = &shifts_module, .state = &roster_state, .state_bytes = sizeof roster_state},
    {.module = &ask_labour_module},
    {.module = &view_records_module},
};

static const ev_subsystem subsystem = {.name = "staff", .catalog = &staff_catalog, .instances = instances,
                                       .instance_count = 4};

static const ev_kind_ref inputs[] = {
    {STAFF_CALL_ASKED, &call_asked_entry},
    {STAFF_CONTRACTS_PUT, &staff_contracts_put_entry},
};

static bool chain_open(void) {
    evtest_config config = {.system_name = "venue", .subsystem = &subsystem, .shared = shared, .shared_count = 2,
                            .module = "staff.view_records", .area = area, .area_bytes = sizeof area,
                            .scratch = scratch, .scratch_bytes = sizeof scratch, .system_number = 1};
    evtest_kit_config extra = {.journal = journal, .journal_bytes = sizeof journal, .step_bytes = CHAIN_STEP_BYTES,
                               .inputs = inputs, .input_count = 2};
    if (!shifts_calendar_foreign_open(&calendar_foreign, NULL)) return false;
    config.foreign = &calendar_foreign.catalog;
    if (evtest_kit_open(&kit, &config, &extra, NULL) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "staff.contracts", rb_book(), sizeof(contracts_book)) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "staff.roster", rb_roster(), sizeof(shifts_roster)) != EVTEST_OK) return false;
    if (evtest_kit_preset(&kit, "venue.calendar", rb_calendar(), sizeof(venue_calendar_calendar)) != EVTEST_OK) {
        return false;
    }
    return evtest_kit_preset(&kit, "venue.people", rb_people(), sizeof(venue_people_people)) == EVTEST_OK;
}

static call_request chain_call(uint16_t tool, uint32_t args_bytes) {
    call_request call = {.ticket = {.conn = chain_conn, .person = RB_ALEX, .tool = tool, .caller = CALL_CALLER_PERSON},
                         .starts = 0x0102030405060708u, .address = {.system = 1, .slot = 4}, .args_bytes = args_bytes};
    return call;
}

static bool asked(uint16_t tool, const char *arguments, int64_t now_utc) {
    uint32_t length = (uint32_t)strlen(arguments);
    call_request call = chain_call(tool, length);
    evtest_event event = {.kind = STAFF_CALL_ASKED, .len = CALL_REQUEST_BYTES + length, .payload = sent,
                          .time_us = now_utc * MICROSECONDS};
    if (CALL_REQUEST_BYTES + length > sizeof sent) return false;
    memcpy(sent, &call, sizeof call);
    memcpy(sent + sizeof call, arguments, length);
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

static bool put_stepped(const staff_put_contract *request, int64_t now_utc) {
    evtest_event event = {.kind = STAFF_CONTRACTS_PUT, .len = sizeof *request, .payload = sent,
                          .time_us = now_utc * MICROSECONDS};
    memcpy(sent, request, sizeof *request);
    return evtest_kit_step(&kit, &event) == EVTEST_OK;
}

static bool output_found(uint16_t kind, const unsigned char **payload, uint32_t *bytes) {
    ev_head head;
    uint32_t count = evtest_output_count(&kit.bench);
    for (uint32_t index = 0; index < count; index++) {
        if (evtest_output(&kit.bench, index, &head, payload) && head.kind == kind) {
            *bytes = head.len;
            return true;
        }
    }
    return false;
}

static bool replied(const char *text, bool is_error) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    call_reply fixed;
    core_buf_t buffer;
    if (!output_found(STAFF_CALL_REPLY, &payload, &bytes) || bytes < CALL_REPLY_BYTES) return false;
    memcpy(&fixed, payload, sizeof fixed);
    if (fixed.conn != chain_conn || fixed.is_error != (is_error ? 1u : 0u)) return false;
    if (fixed.bytes != bytes - CALL_REPLY_BYTES || !core_buf_init(&buffer, rendered, ROWS_TEXT_MAX)) return false;
    if (rows_render(payload + CALL_REPLY_BYTES, fixed.bytes, &buffer) != ROWS_RENDERED) return false;
    return core_str_eq(core_buf_str(&buffer), core_str_from_cstr(text));
}

static bool answered_with(uint8_t outcome, uint8_t reason, uint32_t shifts, uint32_t minutes) {
    const unsigned char *payload = NULL;
    uint32_t bytes = 0;
    staff_answered_records answered;
    if (!output_found(STAFF_ANSWERED_RECORDS, &payload, &bytes) || bytes != sizeof answered) return false;
    memcpy(&answered, payload, sizeof answered);
    if (answered.outcome != outcome || answered.reason != reason) return false;
    return answered.shifts == shifts && answered.minutes == minutes;
}

static const contracts_book *chain_book(void) {
    uint32_t bytes = 0;
    const contracts_book *book = evtest_state(&kit.bench, "staff.contracts", &bytes);
    return bytes == sizeof *book ? book : NULL;
}

static int64_t chain_now(void) {
    return rb_local("2026-11-28", 12, 0);
}

static bool owners_scene(void) {
    staff_contract alex = rb_contract_of(RB_ALEX, STAFF_KIND_OWNER, "2026-12-01", 0);
    staff_contract sam = rb_contract_of(RB_SAM, STAFF_KIND_OWNER, "2026-11-01", 0);
    rb_row_spec row = {RB_FRI, RB_BARMAN, 2, 0, RB_SAM};
    return rb_scene() && rb_contract(&alex) && rb_contract(&sam) && rb_row(&row) && chain_open();
}

static void t_an_overlap_refused_by_the_ask_reads_as_the_old_text(ctest_t *test) {
    CHECK(test, owners_scene());
    CHECK(test, asked(STAFF_TOOL_SET_CONTRACT, "{\"person\":1,\"kind\":\"owner\",\"start_date\":\"2026-12-15\"}",
                      chain_now()));
    CHECK(test, answered_with(STAFF_OUTCOME_REFUSED, STAFF_CONTRACT_REASON_OVERLAP, 1, 0));
    CHECK(test, replied("Refused: Alex Example (1) already has contract 1 on 2026-12-15; end it first. Nothing changed.\n",
                        true));
    CHECK(test, asked(STAFF_TOOL_SET_CONTRACT,
                      "{\"person\":2,\"kind\":\"full_time\",\"daily_hours\":8,\"start_date\":\"2026-09-01\","
                      "\"end_date\":\"2026-11-05\"}",
                      chain_now()));
    CHECK(test, replied("Refused: Sam Sample (2) already has contract 2 on 2026-11-01; end it first. Nothing changed.\n",
                        true));
}

static void t_an_overlap_refused_by_the_handler_reads_as_the_old_text(ctest_t *test) {
    staff_put_contract request = {.call = chain_call(STAFF_TOOL_SET_CONTRACT, 0), .kind = STAFF_KIND_OWNER,
                                  .person = RB_ALEX, .start_day = rb_day("2026-12-15")};
    staff_contract nameless = rb_contract_of(RB_JO, STAFF_KIND_OWNER, "2026-10-01", 0);
    CHECK(test, owners_scene());
    CHECK(test, put_stepped(&request, chain_now()));
    CHECK(test, answered_with(STAFF_OUTCOME_REFUSED, STAFF_CONTRACT_REASON_OVERLAP, 1, 0));
    CHECK(test, replied("Refused: Alex Example (1) already has contract 1 on 2026-12-15; end it first. Nothing changed.\n",
                        true));
    request.person = RB_JO;
    request.start_day = rb_day("2026-11-20");
    CHECK(test, rb_scene() && rb_contract(&nameless));
    rb_person(RB_JO, "", "jo@example.com", true);
    CHECK(test, chain_open() && put_stepped(&request, chain_now()));
    CHECK(test, replied("Refused: person 4 (4) already has contract 1 on 2026-11-20; end it first. Nothing changed.\n",
                        true));
}

static void t_an_approval_refused_by_rule_findings_lists_them_as_the_old_text(ctest_t *test) {
    staff_contract part = rb_contract_of(RB_ALEX, STAFF_KIND_PART_TIME, "2026-11-01", 240);
    rb_row_spec row = {RB_FRI, RB_BARMAN, 1, STAFF_ROW_TIMES_FIXED, RB_ALEX};
    CHECK(test, rb_scene() && rb_contract(&part) && rb_row(&row) && chain_open());
    CHECK(test, asked(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2026-12\"}", chain_now()));
    CHECK(test, answered_with(STAFF_OUTCOME_REFUSED, 0, 1, 1));
    CHECK(test, replied("Refused: the schedule of 2026-12 breaks 1 rule; nothing approved.\n"
                        "- SHIFT_TOO_LONG Alex Example (1) Fri 2026-12-04 (rule 1)\n",
                        true));
    CHECK(test, chain_book() != NULL && contracts_approval_of(chain_book(), rb_day("2026-12-01")) == NULL);
}

static void t_an_approved_schedule_exports_the_day_it_was_approved(ctest_t *test) {
    CHECK(test, owners_scene());
    CHECK(test, asked(STAFF_TOOL_APPROVE_SCHEDULE, "{\"month\":\"2026-12\"}", chain_now()));
    CHECK(test, answered_with(STAFF_OUTCOME_CHANGED, 0, 1, 540));
    CHECK(test, replied("Approved the schedule of 2026-12: 1 shift, 9:00 planned.\n", false));
    CHECK_EQ_I64(test, contracts_approved_on(chain_book(), rb_day("2026-12-01")), rb_day("2026-11-28"));
    CHECK(test, asked(STAFF_TOOL_EXPORT_SCHEDULE, "{\"month\":\"2026-12\",\"part\":\"schedule\"}",
                      rb_local("2026-12-20", 9, 0)));
    CHECK(test, replied("person;contract;date;start;end;position;worked;night;converted;approved_on\n"
                        "Sam Sample;2;2026-12-04;21:00;06:00;barman;9:00;8:00;10:09;2026-11-28\n",
                        false));
}

CTEST_SUITE("view_records_chain",
            {"an_overlap_refused_by_the_ask_reads_as_the_old_text", t_an_overlap_refused_by_the_ask_reads_as_the_old_text},
            {"an_overlap_refused_by_the_handler_reads_as_the_old_text",
             t_an_overlap_refused_by_the_handler_reads_as_the_old_text},
            {"an_approval_refused_by_rule_findings_lists_them_as_the_old_text",
             t_an_approval_refused_by_rule_findings_lists_them_as_the_old_text},
            {"an_approved_schedule_exports_the_day_it_was_approved",
             t_an_approved_schedule_exports_the_day_it_was_approved})
