#include <string.h>

#include "tools/convert/front/old/old_notify.h"
#include "tools/dump/new/fixture/dumpfixture.h"

enum {
    ADAPTER_FAILING = 0x0D01,
    ADAPTER_VIVA = 4,
    ADAPTER_ICASH = 2,
    NIGHT_AT = 4,
    WORD_BYTES = 4,
    BYTE_BITS = 8,
    RECORDER = 3,
    FIRST_NOTIFICATION = 1
};

static void put_word(uint8_t *into, uint32_t value) {
    for (uint32_t index = 0; index < WORD_BYTES; index++) into[index] = (uint8_t)(value >> (BYTE_BITS * index));
}

static void opened_failing(uint32_t adapter, int32_t night) {
    static const char title[] = "Viva sync failing";
    old_notify_opened_t payload;
    memset(&payload, 0, sizeof payload);
    payload.raised_utc = (int64_t)FIXTURE_FIRST_TIME + 900;
    put_word(payload.subject, adapter);
    put_word(payload.subject + NIGHT_AT, (uint32_t)night);
    memcpy(payload.title, title, sizeof title - 1u);
    payload.night = night;
    payload.kind = ADAPTER_FAILING;
    fixture_fact(OLD_NOTIFY_OPENED, &payload, sizeof payload);
}

void fixture_viva_raises(uint32_t nights) {
    old_notify_done_t done;
    for (uint32_t night = 0; night < nights; night++) opened_failing(ADAPTER_VIVA, FIXTURE_FIRST_DAY - (int32_t)night);
    opened_failing(ADAPTER_ICASH, FIXTURE_FIRST_DAY);
    memset(&done, 0, sizeof done);
    done.notification = FIRST_NOTIFICATION;
    done.person = RECORDER;
    done.done_utc = (int64_t)FIXTURE_FIRST_TIME + 7200;
    fixture_fact(OLD_NOTIFY_DONE, &done, sizeof done);
}
