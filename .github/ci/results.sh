#!/usr/bin/env bash
# .github/ci/results.sh OUT: the test results of a build's --show-full-output listing OUT. Every <name>_results file holds one JSON
# object per line; a line with "summary" is not a test. Prints the counts and every test that did not pass, with its reason; exits 1 if one did not.
set -euo pipefail
files=0 total=0 passed=0
failed="$(mktemp)"
trap 'rm -f "$failed"' EXIT
while read -r target path; do
  case "$target" in *_results) ;; *) continue ;; esac
  [ -f "$path" ] || continue
  files=$((files + 1))
  read -r count good < <(jq -r -s --arg target "$target" '
    [.[] | select(has("summary") | not)] | (length | tostring) + " " + (map(select(.status == "pass")) | length | tostring)' "$path")
  total=$((total + count)) passed=$((passed + good))
  jq -r -c --arg target "$target" 'select(has("summary") | not) | select(.status != "pass") | "  \($target) \(.id) \(.status) \(.reason // "" | .[0:300])"' "$path" >> "$failed"
done < "$1"
echo "result files $files, tests $total, passed $passed, not passed $((total - passed))"
head -n 40 "$failed"
[ "$total" = "$passed" ]
