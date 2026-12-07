#ifndef TOOLS_LOGGEN_SRC_LOGGEN_INTERNAL_H
#define TOOLS_LOGGEN_SRC_LOGGEN_INTERNAL_H

#include "tools/loggen/loggen.h"

typedef enum {
    LOGGEN_CALL_PEOPLE_ADD,
    LOGGEN_CALL_PEOPLE_RENAME,
    LOGGEN_CALL_PEOPLE_REMOVE,
    LOGGEN_CALL_CASH_ADD_IN,
    LOGGEN_CALL_CASH_ADD_OUT,
    LOGGEN_CALL_CASH_REPLACE,
    LOGGEN_CALL_CASH_VOID,
    LOGGEN_CALL_CASH_COUNT,
    LOGGEN_CALL_CASH_BOOK_TILL,
    LOGGEN_CALL_FEEDBACK_REQUEST,
    LOGGEN_CALL_FEEDBACK_REPORT,
    LOGGEN_CALL_FEEDBACK_COMMENT,
    LOGGEN_CALL_FEEDBACK_EDIT,
    LOGGEN_CALL_FEEDBACK_WITHDRAW,
    LOGGEN_CALL_FEEDBACK_STATUS,
    LOGGEN_CALL_RESERVATION_BOOK,
    LOGGEN_CALL_RESERVATION_UPDATE_NEW,
    LOGGEN_CALL_RESERVATION_CANCEL_NEW,
    LOGGEN_CALL_RESERVATION_REINSTATE_NEW,
    LOGGEN_CALL_RESERVATION_UPDATE_SEED,
    LOGGEN_CALL_SHIFT_ASSIGN,
    LOGGEN_CALL_SHIFT_UNASSIGN,
    LOGGEN_CALL_SHIFT_ADD,
    LOGGEN_CALL_SHIFT_REMOVE,
    LOGGEN_CALL_SHIFT_SET_DEFAULTS,
    LOGGEN_CALL_SHIFT_SET_POSITION,
    LOGGEN_CALL_LABOUR_CONTRACT_ADD,
    LOGGEN_CALL_LABOUR_CONTRACT_CHANGE,
    LOGGEN_CALL_LABOUR_SET_ROLE,
    LOGGEN_CALL_LABOUR_APPROVE,
    LOGGEN_CALL_FORECAST_SET,
    LOGGEN_CALL_PAYMENT_REQUEST,
    LOGGEN_CALL_PAYMENT_PAID,
    LOGGEN_CALL_PAYMENT_CANCEL,
    LOGGEN_CALL_INVOICE_FILE,
    LOGGEN_CALL_INVOICE_READING,
    LOGGEN_CALL_INVOICE_CORRECT,
    LOGGEN_CALL_INVOICE_LINK_CASH,
    LOGGEN_CALL_INVOICE_LINK_ELSEWHERE,
    LOGGEN_CALL_INVOICE_UNLINK,
    LOGGEN_CALL_INVOICE_NOT_INVOICE,
    LOGGEN_CALL_BOOKS_ACCOUNT,
    LOGGEN_CALL_BOOKS_STATEMENT,
    LOGGEN_CALL_BOOKS_LINES,
    LOGGEN_CALL_BOOKS_SUGGESTIONS,
    LOGGEN_CALL_BOOKS_MATCH_FULL,
    LOGGEN_CALL_BOOKS_MATCH_ONE,
    LOGGEN_CALL_BOOKS_MATCH_TWO,
    LOGGEN_CALL_BOOKS_MATCH_EACH,
    LOGGEN_CALL_BOOKS_UNMATCH,
    LOGGEN_CALL_BOOKS_VOID,
    LOGGEN_CALL_MONTH_DEVICE,
    LOGGEN_CALL_MONTH_REPORT_PAYMENTS,
    LOGGEN_CALL_MONTH_REPORT_VAT,
    LOGGEN_CALL_MONTH_CLASS,
    LOGGEN_CALL_MONTH_CONFIRM,
    LOGGEN_CALL_MONTH_WAIVE,
    LOGGEN_CALL_MONTH_CLOSE,
    LOGGEN_CALL_MONTH_REOPEN,
    LOGGEN_CALL_NOTIFICATION_DONE,
    LOGGEN_CALL_POS_PRODUCT_ADD,
    LOGGEN_CALL_POS_PRODUCT_UPDATE,
    LOGGEN_CALL_POS_PRODUCT_REMOVE,
    LOGGEN_CALL_POS_PRODUCT_RESTORE,
    LOGGEN_CALL_POS_CATEGORY_ADD,
    LOGGEN_CALL_POS_CATEGORY_UPDATE,
    LOGGEN_CALL_POS_CATEGORY_REMOVE,
    LOGGEN_CALL_SYNC_RUN,
    LOGGEN_CALL_COUNT
} loggen_call_kind;

typedef struct loggen_call_row {
    const char *form;
    const char *arguments;
} loggen_call_row;

typedef struct loggen_args {
    uint64_t first;
    uint64_t second;
    uint64_t third;
} loggen_args;

typedef struct loggen_operands {
    uint64_t seed;
    uint64_t value[3];
} loggen_operands;

typedef void (*loggen_unit_fn)(loggen_t *gen, uint32_t index);

typedef struct loggen_stage {
    const char *name;
    loggen_unit_fn unit;
    uint32_t count;
} loggen_stage;

extern const loggen_call_row loggen_calls[LOGGEN_CALL_COUNT];
extern const loggen_stage loggen_stages[];
extern const uint32_t loggen_stage_total;

uint64_t loggen_mix(uint64_t seed, uint64_t value);
uint64_t loggen_random(loggen_t *gen);
uint32_t loggen_random_below(loggen_t *gen, uint32_t bound);

void loggen_expand(core_buf_t *out, const char *text, const loggen_operands *operands);

void loggen_put(loggen_t *gen, const char *text);
void loggen_put_u64(loggen_t *gen, uint64_t value);
loggen_args loggen_with(uint64_t first, uint64_t second, uint64_t third);
void loggen_text(loggen_t *gen, const char *text, loggen_args args);
void loggen_call_head(loggen_t *gen, loggen_call_kind kind, loggen_args args);
void loggen_call(loggen_t *gen, loggen_call_kind kind, loggen_args args);
void loggen_at(loggen_t *gen, int64_t clock);
void loggen_ticks(loggen_t *gen, uint32_t seconds);
void loggen_capture_booking(loggen_t *gen);

void loggen_day_units(loggen_t *gen, uint32_t day);
bool loggen_next_unit(loggen_t *gen);

void loggen_unit_people(loggen_t *gen, uint32_t day);
void loggen_unit_cash(loggen_t *gen, uint32_t day);
void loggen_unit_feedback(loggen_t *gen, uint32_t day);
void loggen_unit_reservations(loggen_t *gen, uint32_t day);
void loggen_unit_money(loggen_t *gen, uint32_t day);
void loggen_unit_invoices(loggen_t *gen, uint32_t day);
void loggen_unit_books(loggen_t *gen, uint32_t day);
void loggen_unit_monthend(loggen_t *gen, uint32_t day);
void loggen_unit_shop(loggen_t *gen, uint32_t day);
void loggen_unit_staff(loggen_t *gen, uint32_t day);

#endif
