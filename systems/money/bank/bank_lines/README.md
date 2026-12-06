# bank_lines

Helper library (ruling BU1) of the bank-domain parts that `view_card` and `view_requests` both print. Plain formatters (date, time,
euro, UUID, count) are `lib/view/words` (ruling BU2); this library keeps only what no words function gives:

- `bank_lines_limit` and `bank_lines_put_not_shown`: the list budget of 24,000 bytes with 128 kept for the closing line
  `<k> more not shown; call again with offset <n>.`
- `bank_lines_sum`: a saturating 64-bit sum (stored values may be anything, ruling T1).
- `bank_lines_clamped_moment`: the old bank text held a stored instant to 0 .. the start of day 84,005; `words_put_time` holds it
  to the end of that day, so a view passes the instant through this one-line hold (`tests/bank_lines_text_test.c` shows the two
  differ).
- `bank_lines_put_account`: a wallet beneficiary id from its 16 bytes, decimal when the upper 8 bytes are zero (a 64-bit little-endian
  number), otherwise the dashed UUID (`words_put_uuid`); the same text as `wallet_id_to_text`, without depending on the wallet module.
- the row shapes and keys both views use (`view_card` ties its own to them with static asserts).
