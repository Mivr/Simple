#ifndef SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_DIRECT_H
#define SYSTEMS_MONEY_BANK_WALLET_TESTS_WALLET_DIRECT_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/money/bank/wallet/tests/wallet_bench.h"

enum { DIRECT_RECORDS = 16, DIRECT_RECORD_BYTES = 128 };

typedef struct direct_sink {
    uint16_t kinds[DIRECT_RECORDS];
    uint32_t lengths[DIRECT_RECORDS];
    unsigned char bytes[DIRECT_RECORDS][DIRECT_RECORD_BYTES];
    uint32_t reserves;
    uint32_t commits;
} direct_sink;

typedef struct direct_call {
    uint16_t kind;
    const void *payload;
    uint32_t payload_bytes;
    const wallet_book *book;
} direct_call;

const direct_sink *wallet_direct_run(const direct_call *call);
bool direct_only_rejected(const direct_sink *sink, uint8_t command, uint8_t reason);

#endif
