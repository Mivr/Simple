#ifndef TOOLS_CONVERT_BOOKS_BOOKS_CONVERT_H
#define TOOLS_CONVERT_BOOKS_BOOKS_CONVERT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/textparts/textparts.h"
#include "systems/money/books/bankbook/bankbook.h"
#include "systems/money/books/catalog/books_catalog.h"
#include "systems/money/books/recon/recon.h"
#include "systems/money/invoices/catalog/invoices_catalog.h"
#include "systems/money/shared/money_invoices/money_invoices.h"
#include "tools/convert/frame/convert.h"

enum {
    BOOKS_CONVERT_SYSTEM = 1,
    BOOKS_CONVERT_ITEMS = 40,
    BOOKS_CONVERT_STAGES = 7,
    BOOKS_CONVERT_TEXT_BYTES = 256,
    BOOKS_CONVERT_PAYLOAD_BYTES = 2048
};

typedef enum books_convert_held {
    BOOKS_CONVERT_HELD_NONE = 0,
    BOOKS_CONVERT_HELD_FILE,
    BOOKS_CONVERT_HELD_READING,
    BOOKS_CONVERT_HELD_CORRECTED,
    BOOKS_CONVERT_HELD_MARKED,
    BOOKS_CONVERT_HELD_PAYMENT,
    BOOKS_CONVERT_HELD_LINE,
    BOOKS_CONVERT_HELD_MEMBER,
    BOOKS_CONVERT_HELD_DISSOLVE,
    BOOKS_CONVERT_HELD_LONE
} books_convert_held;

typedef struct books_convert_stage {
    uint32_t owner;
    uint8_t field;
    uint8_t open;
    uint16_t capacity;
    textparts_state_t state;
    uint8_t reserved[2];
    char text[BOOKS_CONVERT_TEXT_BYTES];
} books_convert_stage;

typedef struct books_convert_hold {
    books_convert_held held;
    uint32_t count;
    uint32_t owner;
    uint16_t lone_type;
    uint8_t lone_field;
    uint8_t reserved;
    convert_old items[BOOKS_CONVERT_ITEMS];
} books_convert_hold;

typedef struct books_convert {
    books_convert_hold hold;
    books_convert_stage stage[BOOKS_CONVERT_STAGES];
    money_invoices_state invoices;
    bankbook_state bankbook;
    recon_state recon;
    _Alignas(8) unsigned char payload[BOOKS_CONVERT_PAYLOAD_BYTES];
} books_convert;

void books_convert_reset(books_convert *books);
bool books_convert_claims(uint16_t type);
convert_mapping books_convert_mapping(books_convert *books);

#endif
