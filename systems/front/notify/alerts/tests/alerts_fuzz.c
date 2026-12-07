#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/front/notify/alerts/tests/alerts_direct.h"
#include "systems/front/notify/alerts/tests/alerts_model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STORED_MAX = 12, OPS_MAX = 3, TITLE_VARIANTS = 9, NOTE_VARIANTS = 7 };

typedef struct reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} reader;

static model_list model;
static bool direct;
static alerts_list held;
static alerts_direct_sink sink;
static model_output expected;
static model_record folded;
static char long_note[MODEL_NOTE + 2];
static char long_title[MODEL_TITLE + 2];

static void require(bool holds) {
    if (!holds) abort();
}

static uint8_t next_byte(reader *input) {
    return input->place < input->size ? input->data[input->place++] : 0u;
}

static uint16_t known_kind(uint8_t pick) {
    static const uint16_t kinds[] = {0x0601, 0x0602, 0x0603, 0x0C01, 0x0C02, 0x0D01, 0x0E01, 0x1001, 0x1002, 0x1003,
                                     0x1004, 0x1005, 0x0D02, 0x0000, 0xFFFF, 0x0600, 0x1006};
    return kinds[pick % (sizeof kinds / sizeof kinds[0])];
}

static int32_t night_of(uint8_t pick) {
    static const int32_t nights[] = {BENCH_NIGHT, 0, -1, INT32_MIN, INT32_MAX};
    return nights[pick % (sizeof nights / sizeof nights[0])];
}

static int64_t amount_of(uint8_t pick) {
    static const int64_t amounts[] = {0, BENCH_AMOUNT, INT64_MIN, INT64_MAX, -1};
    return amounts[pick % (sizeof amounts / sizeof amounts[0])];
}

static int64_t time_of(uint8_t pick) {
    static const int64_t times[] = {0, INT64_MIN, INT64_MAX, 1796000000000000LL, 86400000000LL};
    return times[pick % (sizeof times / sizeof times[0])];
}

static const char *title_of(uint8_t pick) {
    static const char *const titles[TITLE_VARIANTS] = {"Invoice 0000123 not paid", "", "abcdefghijklmnopqrstuvwxyz012345",
                                                       "Bad \xD0 byte", "Tab\there", "Фактура 31", "Over\xC0\x80long",
                                                       "Surrogate \xED\xA0\x80", "Unit\x1Fsep"};
    return titles[pick % TITLE_VARIANTS];
}

static const char *note_of(uint8_t pick) {
    static const char *const notes[NOTE_VARIANTS] = {NULL, "n", "paid by transfer", "", "Ж", NULL, "sixbyt"};
    if (pick % NOTE_VARIANTS == 5u) {
        memset(long_note, 'n', MODEL_NOTE);
        long_note[MODEL_NOTE] = '\0';
        return long_note;
    }
    return notes[pick % NOTE_VARIANTS];
}

static uint32_t mode_of(const uint8_t *data, size_t size) {
    uint32_t hash = 2166136261u;
    for (size_t place = 0; place < size; place++) hash = (hash ^ data[place]) * 16777619u;
    return (hash >> 13) % 16u;
}

static const alerts_list *list_now(void) {
    return direct ? &held : alerts_bench_list();
}

static void direct_fold(const model_record *record, int64_t time_us) {
    const ev_selector *selector = &alerts_module.selectors[0];
    ev_head head = {.len = record->length, .kind = record->kind, .seq = 1, .time_us = time_us};
    for (uint32_t place = 0; place < selector->fold_count; place++) {
        if (selector->folds[place].kind == record->kind) selector->folds[place].fold(&held, &head, record->bytes);
    }
}

static uint32_t notification_of(uint8_t pick) {
    uint32_t count = list_now()->n_records;
    uint32_t choices[] = {0, 1, 2, count, count + 1u, NOTIFY_CAP, NOTIFY_CAP + 1u, UINT32_MAX};
    return choices[pick % (sizeof choices / sizeof choices[0])];
}

static uint32_t person_of(uint8_t pick) {
    static const uint32_t persons[] = {BENCH_PERSON, 0, UINT32_MAX, 1};
    return persons[pick % (sizeof persons / sizeof persons[0])];
}

static bench_raise raise_from(reader *input) {
    bench_raise spec = alerts_bench_spec(known_kind(next_byte(input)), next_byte(input) % 6u);
    spec.night = night_of(next_byte(input));
    spec.amount = amount_of(next_byte(input));
    spec.title = title_of(next_byte(input));
    return spec;
}

static void opened_record(const bench_raise *spec, model_record *record) {
    notify_opened opened = {.kind = spec->kind, .title_bytes = (uint16_t)strlen(spec->title), .night = spec->night,
                            .amount_cents = spec->amount};
    alerts_bench_subject(opened.subject, spec->number);
    memcpy(record->bytes, &opened, sizeof opened);
    memcpy(record->bytes + sizeof opened, spec->title, opened.title_bytes);
    record->kind = NOTIFY_OPENED;
    record->length = (uint32_t)sizeof opened + opened.title_bytes;
}

static void stored_opened(reader *input) {
    bench_raise spec = raise_from(input);
    int64_t time_us = time_of(next_byte(input));
    opened_record(&spec, &folded);
    if (direct) direct_fold(&folded, time_us);
    else require(alerts_bench_fold_opened(&spec, time_us) == EVTEST_OK);
    alerts_model_fold(&model, &folded, time_us);
}

static void stored_done(reader *input) {
    bench_mark mark = {.notification = notification_of(next_byte(input)), .person = person_of(next_byte(input)),
                       .note = note_of(next_byte(input))};
    int64_t time_us = time_of(next_byte(input));
    notify_done done = {.notification = mark.notification, .person = mark.person,
                        .note_bytes = mark.note == NULL ? 0u : (uint16_t)strlen(mark.note)};
    memcpy(folded.bytes, &done, sizeof done);
    if (done.note_bytes > 0u) memcpy(folded.bytes + sizeof done, mark.note, done.note_bytes);
    folded.kind = NOTIFY_DONE;
    folded.length = (uint32_t)sizeof done + done.note_bytes;
    if (direct) direct_fold(&folded, time_us);
    else require(alerts_bench_fold_done(&mark, time_us) == EVTEST_OK);
    alerts_model_fold(&model, &folded, time_us);
}

static void stored_counted(uint8_t which, reader *input) {
    uint8_t reason = (uint8_t)(1u + next_byte(input) % 9u);
    uint16_t kind = known_kind(next_byte(input));
    uint32_t notification = notification_of(next_byte(input));
    notify_rejected rejected = {.kind = kind, .reason = reason};
    notify_refused refused = {.notification = notification, .request = (uint8_t)(1u + reason % 2u),
                              .reason = (uint8_t)(1u + reason % 8u)};
    alerts_bench_subject(rejected.subject, next_byte(input) % 6u);
    folded.kind = which == 2u ? NOTIFY_REJECTED : NOTIFY_REFUSED;
    folded.length = which == 2u ? (uint32_t)sizeof rejected : (uint32_t)sizeof refused;
    memcpy(folded.bytes, which == 2u ? (const void *)&rejected : (const void *)&refused, folded.length);
    if (direct) direct_fold(&folded, 0);
    else if (which == 2u) require(alerts_bench_fold_rejected(kind, rejected.subject[0], reason) == EVTEST_OK);
    else require(alerts_bench_fold_refused(notification, refused.request, refused.reason) == EVTEST_OK);
    alerts_model_fold(&model, &folded, 0);
}

static void stored_record(reader *input) {
    uint8_t which = next_byte(input) % 4u;
    if (which == 0u) stored_opened(input);
    else if (which == 1u) stored_done(input);
    else stored_counted(which, input);
}

static void compare(void) {
    ev_head head;
    const unsigned char *payload = NULL;
    require(alerts_bench_count() == expected.count);
    for (uint32_t place = 0; place < expected.count; place++) {
        require(evtest_output(&alerts_bench_kit()->bench, place, &head, &payload));
        require(head.kind == expected.record[place].kind && head.len == expected.record[place].length);
        require(memcmp(payload, expected.record[place].bytes, head.len) == 0);
    }
}

static void compare_direct(void) {
    require(sink.reserves == expected.count && sink.commits == expected.count);
    for (uint32_t place = 0; place < expected.count; place++) {
        require(sink.kinds[place] == expected.record[place].kind && sink.lengths[place] == expected.record[place].length);
        require(memcmp(sink.bytes[place], expected.record[place].bytes, sink.lengths[place]) == 0);
    }
}

static void fold_expected(int64_t time_us) {
    for (uint32_t place = 0; place < expected.count; place++) alerts_model_fold(&model, &expected.record[place], time_us);
}

static void finish_step(bool step, int64_t time_us) {
    if (direct) {
        for (uint32_t place = 0; place < expected.count; place++) direct_fold(&expected.record[place], time_us);
    } else {
        require(!evtest_kit_spoiled(alerts_bench_kit()));
        if (!step) require(evtest_kit_fold_outputs(alerts_bench_kit()) == EVTEST_OK);
    }
    fold_expected(time_us);
    require(alerts_model_same(&model, list_now()));
}

static void deliver_direct(uint16_t kind, const void *payload, uint32_t payload_bytes, const char *tail) {
    alerts_direct_call call = {.kind = kind, .payload = payload, .payload_bytes = payload_bytes,
                               .tail = (const unsigned char *)tail, .tail_bytes = tail == NULL ? 0u : (uint32_t)strlen(tail),
                               .list = &held};
    alerts_direct_run(&call, &sink);
    compare_direct();
}

static void run_raise(reader *input) {
    bench_raise spec = raise_from(input);
    bool step = (next_byte(input) & 1u) != 0u;
    notify_raise raise = {.kind = spec.kind, .title_bytes = (uint16_t)strlen(spec.title), .night = spec.night,
                          .amount_cents = spec.amount};
    model_raise_in given = {.raise = &raise, .title = spec.title, .title_bytes = raise.title_bytes};
    alerts_bench_subject(raise.subject, spec.number);
    alerts_model_raise(&model, &given, &expected);
    if (direct) {
        deliver_direct(NOTIFY_RAISE, &raise, sizeof raise, spec.title);
    } else {
        require(alerts_bench_raise(&spec, step) == EVTEST_OK);
        compare();
    }
    finish_step(step, alerts_bench_now_us());
}

static void run_mark(reader *input) {
    bench_mark spec = {.notification = notification_of(next_byte(input)), .person = person_of(next_byte(input)),
                       .note = note_of(next_byte(input))};
    bool step = (next_byte(input) & 1u) != 0u;
    uint32_t note_bytes = spec.note == NULL ? 0u : (uint32_t)strlen(spec.note);
    notify_mark_done mark = {.call = alerts_bench_call(spec.person), .notification = spec.notification,
                             .note_bytes = (uint16_t)note_bytes};
    model_mark_in given = {.mark = &mark, .note = spec.note, .note_bytes = note_bytes};
    alerts_model_mark(&model, &given, &expected);
    if (direct) {
        deliver_direct(NOTIFY_MARK_DONE, &mark, sizeof mark, spec.note);
    } else {
        require(alerts_bench_mark(&spec, step) == EVTEST_OK);
        compare();
    }
    finish_step(step, alerts_bench_later_us());
}

static void run_long(uint8_t operation) {
    bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, 1);
    bench_mark mark = {.notification = 1, .person = BENCH_PERSON, .note = long_note};
    memset(long_title, 't', MODEL_TITLE + 1u);
    memset(long_note, 'n', MODEL_NOTE + 1u);
    spec.title = long_title;
    if (operation == 0u) require(alerts_bench_raise(&spec, false) == EVTEST_INVALID);
    else require(alerts_bench_mark(&mark, false) == EVTEST_INVALID);
    long_title[MODEL_TITLE + 1u] = '\0';
    long_note[MODEL_NOTE + 1u] = '\0';
}

static void run_operation(reader *input) {
    uint8_t operation = next_byte(input) % 5u;
    if (operation <= 1u) run_raise(input);
    else if (operation <= 3u) run_mark(input);
    else if (!direct) run_long(next_byte(input) % 2u);
}

static void fill_both(uint32_t count) {
    for (uint32_t number = 1; number <= count; number++) {
        bench_raise spec = alerts_bench_spec(NOTIFY_KIND_INVOICE_UNPAID, number);
        opened_record(&spec, &folded);
        if (direct) direct_fold(&folded, alerts_bench_now_us());
        else require(alerts_bench_fold_opened(&spec, alerts_bench_now_us()) == EVTEST_OK);
        alerts_model_fold(&model, &folded, alerts_bench_now_us());
    }
}

static alerts_list preset;

static void preset_both(uint8_t choice) {
    static const uint32_t used[] = {0, ALERTS_NOTE_POOL - 5u, ALERTS_NOTE_POOL, UINT32_MAX, ALERTS_NOTE_POOL - 160u};
    static const uint32_t counts[] = {0, UINT32_MAX, NOTIFY_CAP, NOTIFY_CAP - 1u, NOTIFY_CAP + 1u};
    preset = *list_now();
    preset.note_used = used[choice % (sizeof used / sizeof used[0])];
    if (choice >= 64u) preset.n_records = counts[(choice / 64u + choice % 3u) % (sizeof counts / sizeof counts[0])];
    if (direct) held = preset;
    else require(evtest_kit_preset(alerts_bench_kit(), "notify.list", &preset, sizeof preset) == EVTEST_OK);
    model.note_used = preset.note_used;
    model.count = preset.n_records;
}

static void refold_case(void) {
    static alerts_list before;
    before = *alerts_bench_list();
    require(evtest_kit_refold(alerts_bench_kit()) == EVTEST_OK);
    require(memcmp(&before, alerts_bench_list(), sizeof before) == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    reader input = {data, size, 0};
    uint8_t header = next_byte(&input);
    uint32_t stored = next_byte(&input) % (STORED_MAX + 1u);
    static const uint32_t fills[] = {3, NOTIFY_CAP - 1u, NOTIFY_CAP, NOTIFY_CAP - 2u};
    bool refoldable = true;
    direct = mode_of(data, size) != 0u;
    if (direct) memset(&held, 0, sizeof held);
    else require(alerts_bench_open());
    alerts_model_clear(&model);
    if ((header & 60u) == 60u && next_byte(&input) % 32u == 0u) fill_both(fills[next_byte(&input) % 4u]);
    if ((header & 2u) != 0u) {
        preset_both(next_byte(&input));
        refoldable = false;
    }
    for (uint32_t place = 0; place < stored; place++) stored_record(&input);
    require(alerts_model_same(&model, list_now()));
    for (uint32_t place = 0; place <= (header >> 6) % OPS_MAX; place++) run_operation(&input);
    if ((header & 9u) == 9u && refoldable && !direct) refold_case();
    return 0;
}
