# bank_lines

Helper library (ruling BU1) for the texts that `view_card` and `view_requests` both print, so one rule lives in one place:
`bank_lines_put_date` (`YYYY-MM-DD`, days clamped to 0..84,005), `bank_lines_put_time` (local `YYYY-MM-DD HH:MM`, base offset 7,200 s
with summer time), `bank_lines_put_money` and `bank_lines_put_eur` (two decimals, ` EUR` for euro), `bank_lines_put_account`
(`wallet_id_to_text`), `bank_lines_put_not_shown` (`<k> more not shown; call again with offset <n>.`), `bank_lines_sum` (a saturating
sum), `bank_lines_limit` (the list budget: start + 24,000 - 128) and the row shapes and keys both views use.
Tests: `tests/bank_lines_text_test.c`.
