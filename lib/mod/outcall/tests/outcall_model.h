#ifndef LIB_MOD_OUTCALL_TESTS_OUTCALL_MODEL_H
#define LIB_MOD_OUTCALL_TESTS_OUTCALL_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/mod/outcall/outcall.h"
#include "lib/rt/evcontract/evcontract.h"

enum { OUTCALL_MODEL_RECORD_BYTES = 128, OUTCALL_MODEL_RECORDS = 48, OUTCALL_MODEL_WANTS = 512 };

typedef struct outcall_model_record {
    ev_head head;
    unsigned char payload[OUTCALL_MODEL_RECORD_BYTES];
} outcall_model_record;

typedef struct outcall_model_want {
    uint32_t dones;
    uint32_t gos;
    uint8_t unsure;
    uint8_t reserved[7];
} outcall_model_want;

typedef struct outcall_model_book {
    outcall_calls calls;
    outcall_blobs blobs;
    uint32_t ids[OUTCALL_QUEUE_SLOTS];
    outcall_model_want wants[OUTCALL_MODEL_WANTS];
    uint32_t want_count;
    uint32_t broken;
} outcall_model_book;

typedef struct outcall_model {
    outcall_model_book book;
    uint32_t record_count;
    uint32_t refusing;
    bool refused;
    uint8_t reserved[7];
    outcall_model_record records[OUTCALL_MODEL_RECORDS];
} outcall_model;

void outcall_model_reset(outcall_model *model);
void outcall_model_fold(outcall_model *model, const ev_head *head, const unsigned char *payload);
void outcall_model_step(outcall_model *model, const ev_head *input, const unsigned char *payload);
bool outcall_model_settled(const outcall_model *model);
bool outcall_model_answered(const outcall_model *model);
void outcall_model_post_wake(outcall_model *model, const ev_head *input, const unsigned char *payload, uint32_t first);
uint32_t outcall_model_folded(uint32_t wake_s, const unsigned char *payload);

#endif
