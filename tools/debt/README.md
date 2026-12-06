# tools/debt: the committed gate debt

`baseline.tsv` is the list of structure findings of the C gate that wave 5 still has, written by the gate's `tools/debt.sh
--write-baseline`. `tools/debtcheck.sh <base-rev>` (the sixth check of `tools/wave5-check.sh`) judges the packages a change touches and
fails on any finding beyond this list: a key that is new, a key that comes more times, or a size finding whose value grew. A finding
that moves to another line keeps its key. The list only shrinks.

## Who rewrites it, and when
- Only the lead rewrites `baseline.tsv`, with the gate's `tools/debt.sh --write-baseline tools/debt/baseline.tsv lib apps systems`
  (the paths of `plan/wave5/gate-debt.md`), in its own commit.
- Only to remove keys (a task fixed findings, so the list shrinks), or at a ruling of the owner that names the keys.
- Never to accept new debt silently: a finding that a task adds is fixed in that task, not written into this file. A diff of the
  file that adds a key or raises a count or a value is refused in review.
- The file committed with T702a is a placeholder written at wave5 f8db1b62; the lead rewrites it at the merge of T702a.

## What the ratchet cannot see
`debtcheck.sh` runs the gate on the touched packages only, so a rule across targets sees only the targets of that run:
`duplicate-definition`, `indirect-cycle-possible`, `identifier-collision` and `recursion`. A new duplicate of a function in an untouched
package, a new cycle through one, or a name that now collides with an untouched module is not found. A changed header does not
touch the packages that include it. A dependency outside the run gives no `missing-dep-facts`. Only the release mode is measured.

The lead's periodic full run covers these: `debt.sh --baseline tools/debt/baseline.tsv lib apps systems` on the integration branch
(before each merge round, and always before the baseline is rewritten). The full run judges in batches by second-level directory, so
it sees across the packages of a directory, not across the whole tree. Any key it prints beyond the baseline is a task to fix or a
reason to stop the merge.

## Environment of the check
`RIGOR_GATE_DIR`, `RIGOR_CLANG`, `RIGOR_SYSROOT`, `RIGOR_MBEDTLS` (defaults: the lead's `/data/simple-cache/gate-debt`, `gate-tc`),
`DEBTCHECK_BASELINE` (default this file) and `DEBTCHECK_CELL` (default `simple`). A missing piece is exit 2, naming it.
