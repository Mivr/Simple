# books books_labels

A helper library (BU1): plain formatting of the names and labels the books views print, from plain values only. It reads no
module and no catalog; it depends on `lib/base/core`, `lib/view/rows`, `lib/view/words` and the shared module
`systems/money/shared/money_venue` (for the person name). The facts it prints come from the module that owns them, read by the
view and passed in: `bankbook_account_label`, `fiscal_device_label`, `fiscal_reports_held`, `monthend_fiscal_waived` and
`monthend_class_held` (T649f step 1).

## Functions

- `books_labels_put_account`: the closetool form. An absent account (NULL label) or an empty label prints "account N".
  Used by `view_status` and `view_export`.
- `books_labels_put_account_held`: the booktool form. Only an absent account (NULL label, as `bankbook_account_label` gives it)
  prints "account N"; a held account with an empty label prints nothing. Used by `view_lines` and `view_match`.
- `books_labels_put_device`: an absent or empty label prints "device N" (closetool and `view_devices` agree).
- `books_labels_put_person`: 0 is "nobody", a named person is the name, else "person N".
- `books_labels_vendor_word`, `books_labels_register_word`, `books_labels_kind_word`: the words of a plain number; anything past
  the table is "other", and every kind but VAT (2) is "payments".
- `books_labels_put_rate`: a VAT rate in hundredths as "20.00".
- `books_labels_put_held`: the both-held text of one kind: the kind word, then the reports joined with " and " ("printed (journal)",
  "printed (file N[, checked][, N figure(s) to check])", "Z sum Z a-b (n)", "Z sum, no Z reports", each with " in BGN" for lev),
  else "waived" or "missing".
- `books_labels_put_waiver`: the waiver text after its prefix: " for <account or device>[ (<kind> report)]" when there is a subject,
  then " by <person> on <date>: <note>.".

The keys (`books_labels_keys`) are the caller's row keys; the text renderer ignores them.

## Two account forms

The old texts differ: booktool (`booktool_put_label`) prints an empty label for a held account, closetool
(`closetool_put_account_label`) prints "account N". Both are kept as named functions; the old texts decide.

## Tests

`books_labels_test` (names, words, rate) and `books_labels_held_test` (held and waiver texts). `tests/mutate.sh` mutates every
guard; each mutant fails one of them. No fuzz: the library takes plain values from the views, and the views' own fuzz models cover
the texts it builds.
