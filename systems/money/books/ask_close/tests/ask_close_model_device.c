#include "systems/money/books/ask_close/tests/ask_close_model.h"

#include <string.h>

enum { CONFIRM_MONTH, CONFIRM_ITEM, CONFIRM_MARK, CONFIRM_ACCOUNT, CONFIRM_DEVICE, CONFIRM_KIND, CONFIRM_NOTE };
enum {
    DEVICE_ID, DEVICE_LABEL, DEVICE_VENDOR, DEVICE_REGISTER, DEVICE_MIRROR, DEVICE_POS, DEVICE_SERIAL, DEVICE_MEMORY,
    DEVICE_FROM, DEVICE_TO, DEVICE_SLOTS
};

static const char item_words[] = "item: give one of statements, fiscal, invoices, bank_matched, cash, shifts, "
                                 "paper_invoices_scanned, undocumented_reviewed or package_sent.";
static const char device_words[] = "device: give a device label or id from devices.";

static const model_pick month_picks[] = {{.json = NULL}, {.json = "\"2026-10\"", .number = 20727},
                                         {.json = "\"2026-13\"", .wrong = "month: give a month as YYYY-MM."}};
static const model_pick item_picks[] = {
    {.json = NULL, .wrong = "item: required."},
    {.json = "\"statements\"", .number = BOOKS_ITEM_STATEMENTS, .text = "statements"},
    {.json = "\"fiscal\"", .number = BOOKS_ITEM_FISCAL, .text = "fiscal"},
    {.json = "\"cash\"", .number = BOOKS_ITEM_CASH, .text = "cash"},
    {.json = "\"package_sent\"", .number = BOOKS_ITEM_PACKAGE_SENT, .text = "package_sent"},
    {.json = "\"paper_invoices_scanned\"", .number = BOOKS_ITEM_PAPER_INVOICES_SCANNED,
     .text = "paper_invoices_scanned"},
    {.json = "\"bank\"", .wrong = item_words},
    {.json = "3", .wrong = item_words}};
static const model_pick mark_picks[] = {{.json = NULL, .number = BOOKS_MARK_CONFIRM},
                                        {.json = "\"waive\"", .number = BOOKS_MARK_WAIVE},
                                        {.json = "\"withdraw\"", .number = BOOKS_MARK_WITHDRAW},
                                        {.json = "\"confirm\"", .number = BOOKS_MARK_CONFIRM},
                                        {.json = "\"maybe\"", .wrong = "mark: give confirm, waive or withdraw."}};
static const model_pick account_picks[] = {
    {.json = NULL}, {.json = "\"wallet-x\"", .number = 2}, {.json = "\"3\"", .number = 3},
    {.json = "\"nope\"", .wrong = "account: give an account label or id from books accounts."},
    {.json = "\"4\"", .wrong = "account: give an account label or id from books accounts."}};
static const model_pick confirm_device_picks[] = {{.json = NULL},
                                                  {.json = "\"bar-a\"", .number = 1},
                                                  {.json = "\"2\"", .number = 2},
                                                  {.json = "\"bar-9\"", .wrong = device_words}};
static const model_pick kind_picks[] = {{.json = NULL, .number = BOOKS_REPORT_BOTH},
                                        {.json = "\"payments\"", .number = BOOKS_REPORT_PAYMENTS},
                                        {.json = "\"vat\"", .number = BOOKS_REPORT_VAT},
                                        {.json = "\"z\"", .wrong = "kind: give payments or vat."}};
static const model_pick note_picks[] = {
    {.json = NULL}, {.json = "\"roll lost\"", .text = "roll lost"},
    {.json = "\"\"", .wrong = "note: give 1 to 48 bytes of text without line breaks."}};

const model_slot model_confirm_slots[] = {
    {"month", month_picks, NULL, sizeof month_picks / sizeof month_picks[0], {0}},
    {"item", item_picks, NULL, sizeof item_picks / sizeof item_picks[0], {0}},
    {"mark", mark_picks, NULL, sizeof mark_picks / sizeof mark_picks[0], {0}},
    {"account", account_picks, NULL, sizeof account_picks / sizeof account_picks[0], {0}},
    {"device", confirm_device_picks, NULL, sizeof confirm_device_picks / sizeof confirm_device_picks[0], {0}},
    {"kind", kind_picks, NULL, sizeof kind_picks / sizeof kind_picks[0], {0}},
    {"note", note_picks, NULL, sizeof note_picks / sizeof note_picks[0], {0}}};

static const model_pick device_picks[] = {{.json = NULL},
                                          {.json = "\"bar-a\"", .number = 1},
                                          {.json = "\"2\"", .number = 2},
                                          {.json = "\"bar-9\"", .wrong = device_words},
                                          {.json = "\"9\"", .wrong = device_words}};
static const model_pick label_picks[] = {
    {.json = NULL}, {.json = "\"bar-z\"", .text = "bar-z"}, {.json = "\"gate-b\"", .text = "gate-b"},
    {.json = "\"Bar\"", .wrong = "label: give 1 to 16 lower-case letters, digits or '-', starting with a letter."}};
static const model_pick vendor_picks[] = {{.json = NULL},
                                          {.json = "\"daisy\"", .number = BOOKS_VENDOR_DAISY},
                                          {.json = "\"datecs\"", .number = BOOKS_VENDOR_DATECS},
                                          {.json = "\"epson\"", .wrong = "vendor: give datecs, daisy or other."}};
static const model_pick register_picks[] = {{.json = NULL},
                                            {.json = "\"bar\"", .number = BOOKS_REGISTER_BAR},
                                            {.json = "\"other\"", .number = BOOKS_REGISTER_OTHER},
                                            {.json = "\"kitchen\"", .wrong = "register: give door, bar or other."}};
static const model_pick mirror_picks[] = {{.json = NULL},
                                          {.json = "\"pos\"", .number = BOOKS_MIRROR_POS},
                                          {.json = "\"none\"", .number = BOOKS_MIRROR_NONE},
                                          {.json = "\"yes\"", .wrong = "mirror: give pos or none."}};
static const model_pick pos_picks[] = {{.json = NULL},
                                       {.json = "4", .number = 4},
                                       {.json = "65535", .number = 65535},
                                       {.json = "0", .wrong = "pos_register: give a whole number from 1 to 65535."}};
static const model_pick serial_picks[] = {{.json = NULL},
                                          {.json = "\"qb000017\"", .text = "QB000017"},
                                          {.json = "\"QD000029\"", .text = "QD000029"},
                                          {.json = "\"qn7\"", .text = "QN7"},
                                          {.json = "\"QB-3\"", .wrong = "serial: give 1 to 16 letters and digits."},
                                          {.json = "\"\"", .wrong = "serial: give 1 to 16 letters and digits."}};
static const model_pick memory_picks[] = {
    {.json = NULL}, {.json = "\"\"", .text = ""}, {.json = "\"77000017\"", .text = "77000017"},
    {.json = "\"12345678901234567\"", .wrong = "fiscal_memory: give 1 to 16 letters and digits."}};
static const model_pick from_picks[] = {
    {.json = NULL}, {.json = "\"2026-12-01\"", .number = 20788}, {.json = "\"2025-05-01\"", .number = 20209},
    {.json = "\"1999-12-31\"", .wrong = "from_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."}};
static const model_pick to_picks[] = {
    {.json = NULL}, {.json = "\"\"", .number = 0}, {.json = "\"2026-11-30\"", .number = 20787},
    {.json = "\"2025-12-31\"", .number = 20453},
    {.json = "\"2026-02-30\"", .wrong = "to_date: give a date as YYYY-MM-DD between 2000-01-01 and 2099-12-31."}};

const model_slot model_device_slots[] = {
    {"device", device_picks, NULL, sizeof device_picks / sizeof device_picks[0], {0}},
    {"label", label_picks, NULL, sizeof label_picks / sizeof label_picks[0], {0}},
    {"vendor", vendor_picks, NULL, sizeof vendor_picks / sizeof vendor_picks[0], {0}},
    {"register", register_picks, NULL, sizeof register_picks / sizeof register_picks[0], {0}},
    {"mirror", mirror_picks, NULL, sizeof mirror_picks / sizeof mirror_picks[0], {0}},
    {"pos_register", pos_picks, NULL, sizeof pos_picks / sizeof pos_picks[0], {0}},
    {"serial", serial_picks, NULL, sizeof serial_picks / sizeof serial_picks[0], {0}},
    {"fiscal_memory", memory_picks, NULL, sizeof memory_picks / sizeof memory_picks[0], {0}},
    {"from_date", from_picks, NULL, sizeof from_picks / sizeof from_picks[0], {0}},
    {"to_date", to_picks, NULL, sizeof to_picks / sizeof to_picks[0], {0}}};

const model_till model_tills[MODEL_DEVICES] = {
    {"bar-a", "QB000017", "77000017", BOOKS_VENDOR_DAISY, BOOKS_REGISTER_BAR, BOOKS_MIRROR_POS, 0, 20209, 0, 0},
    {"gate-b", "QD000029", "06000029", BOOKS_VENDOR_DATECS, BOOKS_REGISTER_DOOR, BOOKS_MIRROR_NONE, 0, 20513, 0, 0},
    {"old-c", "QN7", "", BOOKS_VENDOR_DATECS, BOOKS_REGISTER_BAR, BOOKS_MIRROR_NONE, 0, 20513, 20787, 0}};

static uint8_t number_of(const model_run *run, uint8_t slot) {
    return (uint8_t)model_picked(run, slot)->number;
}

static void item_said(model_run *run, const char *item, const char *rest) {
    char text[MODEL_TEXT_CAP];
    size_t used = strlen("mark: ");
    memcpy(text, "mark: ", used);
    memcpy(text + used, item, strlen(item));
    used += strlen(item);
    memcpy(text + used, rest, strlen(rest) + 1u);
    ask_close_model_fail(run, text);
}

static void mark_rules(model_run *run, uint8_t item, uint8_t action) {
    bool by_person = item >= BOOKS_ITEM_PAPER_INVOICES_SCANNED;
    const char *name = model_picked(run, CONFIRM_ITEM)->text;
    if (action == BOOKS_MARK_CONFIRM && !by_person) item_said(run, name, " is computed; waive it instead.");
    if (action == BOOKS_MARK_WAIVE && by_person) item_said(run, name, " is confirmed by a person; it cannot be waived.");
}

static void subject_rules(model_run *run, uint8_t item, bool waiver_side) {
    if (ask_close_model_given(run, CONFIRM_ACCOUNT) && (item != BOOKS_ITEM_STATEMENTS || !waiver_side)) {
        ask_close_model_fail(run, "account: only to waive statements.");
    }
    if (ask_close_model_given(run, CONFIRM_DEVICE) && (item != BOOKS_ITEM_FISCAL || !waiver_side)) {
        ask_close_model_fail(run, "device: only to waive fiscal.");
    }
    if (ask_close_model_given(run, CONFIRM_KIND) && !ask_close_model_given(run, CONFIRM_DEVICE)) ask_close_model_fail(run, "kind: only with device.");
}

static void confirm_rules(model_run *run) {
    uint8_t item = number_of(run, CONFIRM_ITEM), action = number_of(run, CONFIRM_MARK);
    mark_rules(run, item, action);
    subject_rules(run, item, action != BOOKS_MARK_CONFIRM);
    if (action == BOOKS_MARK_WAIVE && !ask_close_model_given(run, CONFIRM_NOTE)) ask_close_model_fail(run, "note: required to waive.");
    if (action == BOOKS_MARK_WITHDRAW && ask_close_model_given(run, CONFIRM_NOTE)) ask_close_model_fail(run, "note: not with withdraw.");
}

void ask_close_model_confirm(model_run *run) {
    books_monthend_confirm request;
    const char *note = model_picked(run, CONFIRM_NOTE)->text;
    memset(&request, 0, sizeof request);
    if (!model_formats(run, 0, 7)) return;
    confirm_rules(run);
    if (run->failed) return;
    request.call = *run->prefix;
    request.month_day = ask_close_model_given(run, CONFIRM_MONTH) ? 20727 : MODEL_LAST_MONTH;
    request.item = number_of(run, CONFIRM_ITEM);
    request.action = number_of(run, CONFIRM_MARK);
    request.subject = ask_close_model_given(run, CONFIRM_ACCOUNT) ? number_of(run, CONFIRM_ACCOUNT) : number_of(run, CONFIRM_DEVICE);
    request.report = number_of(run, CONFIRM_KIND);
    request.note_len = (uint8_t)(note == NULL ? 0u : strlen(note));
    if (note != NULL) memcpy(request.note, note, request.note_len);
    ask_close_model_put(run->want, BOOKS_MONTHEND_CONFIRM, &request, sizeof request);
}

static void copy_text(char *field, uint8_t *length, const char *text) {
    *length = (uint8_t)strlen(text);
    memcpy(field, text, *length);
}

static void device_request(const model_run *run, books_monthend_set_device *request) {
    static const uint8_t bits[DEVICE_SLOTS] = {0, BOOKS_DEVICE_GIVEN_LABEL, 0, 0, 0, BOOKS_DEVICE_GIVEN_POS_REGISTER, 0,
                                               0, BOOKS_DEVICE_GIVEN_FROM, BOOKS_DEVICE_GIVEN_TO};
    memset(request, 0, sizeof *request);
    request->call = *run->prefix;
    request->device = number_of(run, DEVICE_ID);
    request->vendor = number_of(run, DEVICE_VENDOR);
    request->register_kind = number_of(run, DEVICE_REGISTER);
    request->mirror = number_of(run, DEVICE_MIRROR);
    request->pos_register = (uint16_t)model_picked(run, DEVICE_POS)->number;
    request->from_day = (int32_t)model_picked(run, DEVICE_FROM)->number;
    request->to_day = (int32_t)model_picked(run, DEVICE_TO)->number;
    if (ask_close_model_given(run, DEVICE_LABEL)) copy_text(request->label, &request->label_len, model_picked(run, DEVICE_LABEL)->text);
    if (ask_close_model_given(run, DEVICE_SERIAL)) copy_text(request->serial, &request->serial_len, model_picked(run, DEVICE_SERIAL)->text);
    if (ask_close_model_given(run, DEVICE_MEMORY)) copy_text(request->memory, &request->memory_len, model_picked(run, DEVICE_MEMORY)->text);
    for (uint8_t slot = 0; slot < DEVICE_SLOTS; slot++) {
        if (ask_close_model_given(run, slot)) request->given |= bits[slot];
    }
}

static void addition_rules(model_run *run, const books_monthend_set_device *request) {
    static const char *const required[] = {"label: required.", "vendor: required.", "register: required.",
                                           "mirror: required.", "serial: required.", "from_date: required."};
    static const uint8_t slots[] = {DEVICE_LABEL, DEVICE_VENDOR, DEVICE_REGISTER, DEVICE_MIRROR, DEVICE_SERIAL,
                                    DEVICE_FROM};
    bool has_pos = ask_close_model_given(run, DEVICE_POS);
    for (uint8_t place = 0; place < 6u; place++) {
        if (!ask_close_model_given(run, slots[place])) ask_close_model_fail(run, required[place]);
    }
    if (request->mirror == BOOKS_MIRROR_POS && !has_pos) ask_close_model_fail(run, "pos_register: required with mirror pos.");
    if (request->mirror == BOOKS_MIRROR_NONE && has_pos) ask_close_model_fail(run, "pos_register: not with mirror none.");
    if (request->mirror == BOOKS_MIRROR_POS && request->register_kind == BOOKS_REGISTER_OTHER) {
        ask_close_model_fail(run, "mirror: pos only for register door or bar.");
    }
}

static bool fixed_changed(const model_run *run, const books_monthend_set_device *request, const model_till *held) {
    if (request->vendor != 0u && request->vendor != held->vendor) return true;
    if (request->register_kind != 0u && request->register_kind != held->register_kind) return true;
    if (request->mirror != 0u && request->mirror != held->mirror) return true;
    if (ask_close_model_given(run, DEVICE_SERIAL) && strcmp(model_picked(run, DEVICE_SERIAL)->text, held->serial) != 0) return true;
    return ask_close_model_given(run, DEVICE_MEMORY) && strcmp(model_picked(run, DEVICE_MEMORY)->text, held->memory) != 0;
}

static void device_answer(model_run *run, books_answered *answered, const char *tail) {
    answered->outcome = BOOKS_OUTCOME_REFUSED;
    answered->added = answered->device == 0u ? 1u : 0u;
    model_answer(run, answered, tail, tail == NULL ? 0u : strlen(tail));
    run->failed = false;
}

static bool change_rules(model_run *run, const books_monthend_set_device *request) {
    const model_till *held = &model_tills[request->device - 1u];
    books_answered answered;
    if (request->given == 0u) {
        ask_close_model_fail(run, "device: give label, pos_register, from_date or to_date to change.");
        return true;
    }
    if (fixed_changed(run, request, held)) {
        memset(&answered, 0, sizeof answered);
        answered.device = request->device;
        answered.reason = BOOKS_FISCAL_REJECT_FIXED;
        device_answer(run, &answered, NULL);
        return false;
    }
    if (ask_close_model_given(run, DEVICE_POS) && held->mirror != BOOKS_MIRROR_POS) ask_close_model_fail(run, "pos_register: not with mirror none.");
    return true;
}

typedef struct model_record {
    const char *label;
    const char *serial;
    int32_t from_day;
    int32_t to_day;
} model_record;

static model_record merged(const model_run *run, const books_monthend_set_device *request) {
    model_record record = {"", "", 0, 0};
    if (request->device != 0u) {
        const model_till *held = &model_tills[request->device - 1u];
        record = (model_record){held->label, held->serial, held->from_day, held->to_day};
    }
    if (ask_close_model_given(run, DEVICE_LABEL)) record.label = model_picked(run, DEVICE_LABEL)->text;
    if (ask_close_model_given(run, DEVICE_SERIAL)) record.serial = model_picked(run, DEVICE_SERIAL)->text;
    if (ask_close_model_given(run, DEVICE_FROM)) record.from_day = request->from_day;
    if (ask_close_model_given(run, DEVICE_TO)) record.to_day = request->to_day;
    return record;
}

static int32_t last_day(int32_t to_day) {
    return to_day == 0 ? BOOKS_DAY_MAX : to_day;
}

static uint8_t clash(const model_record *record, uint8_t device, bool by_label) {
    for (uint8_t other = 1; other <= MODEL_DEVICES; other++) {
        const model_till *held = &model_tills[other - 1u];
        if (other == device) continue;
        if (by_label && strcmp(record->label, held->label) == 0) return other;
        if (!by_label && strcmp(record->serial, held->serial) == 0 && held->from_day <= last_day(record->to_day) &&
            record->from_day <= last_day(held->to_day)) {
            return other;
        }
    }
    return 0;
}

static bool clash_free(model_run *run, const books_monthend_set_device *request) {
    model_record record = merged(run, request);
    books_answered answered;
    uint8_t other = clash(&record, request->device, true);
    bool by_label = other != 0u;
    if (!by_label) other = clash(&record, request->device, false);
    if (other == 0u) return true;
    memset(&answered, 0, sizeof answered);
    answered.device = request->device;
    answered.refusal = by_label ? 1u : 2u;
    answered.subject = other;
    device_answer(run, &answered, by_label ? record.label : record.serial);
    return false;
}

void ask_close_model_device(model_run *run) {
    books_monthend_set_device request;
    if (!model_formats(run, 0, DEVICE_SLOTS)) return;
    device_request(run, &request);
    if (request.device == 0u) addition_rules(run, &request);
    if (request.device != 0u && !change_rules(run, &request)) return;
    if (run->failed || !clash_free(run, &request)) return;
    ask_close_model_put(run->want, BOOKS_MONTHEND_SET_DEVICE, &request, sizeof request);
}
