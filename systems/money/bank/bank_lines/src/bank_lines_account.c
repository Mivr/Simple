#include <stdint.h>

#include "systems/money/bank/bank_lines/bank_lines.h"
#include "systems/money/bank/wallet/wallet.h"

enum { ACCOUNT_BYTES = 40 };

void bank_lines_put_account(rows *builder, const uint8_t account[BANK_ID_BYTES]) {
    char shown[ACCOUNT_BYTES];
    size_t length = wallet_id_to_text(account, shown, sizeof shown);
    rows_text(builder, BANK_LINES_KEY_ID, (core_str_t){shown, length});
}
