#!/usr/bin/env bash
# What a CI run builds, as the JSON matrix of the build jobs: {"include": [{"mode": M, "shard": N, "packages": "simple//a: simple//b: ..."}]}.
#
#   .github/ci/plan.sh all SHARDS          every package, in SHARDS shards per mode
#   .github/ci/plan.sh affected BASE MAX   the packages with a changed file and every package that depends on one of them (cquery rdeps),
#                                          one shard per mode for each 25 packages, at most MAX per mode
#
# A changed file that belongs to no package (the root's .buckconfig, gate/, tools/ outside a package) means every package; documents
# and CI files ($quiet) mean none. Packages are put into shards by
# their number of C files, largest first, each to the lightest shard. Run from the root of Simple with BUCK2 set to the Buck2 command.
set -euo pipefail
export LC_ALL=C
modes=(release san)
quiet='^(\.github/|plan/|docs/|[^/]*\.md$|LICENSE|\.gitignore$)'

packages_all() { git ls-files '*BUCK' | grep -v '^gate/' | sed -n 's#/BUCK$##p'; }

# owner: for each path on stdin, the nearest package that holds it, or "-" for none
owner() {
  awk 'NR == FNR { package[$0] = 1; next }
       { path = $0; while (index(path, "/") > 0) { sub(/\/[^\/]*$/, "", path); if (path in package) { print path; next } } print "-" }' \
    <(packages_all) -
}

affected() {
  local base="$1" changed owners
  changed="$(git diff --name-only "$base" HEAD | grep -vE "$quiet" || true)"
  [ -n "$changed" ] || return 0
  owners="$(printf '%s\n' "$changed" | owner | sort -u)"
  if printf '%s\n' "$owners" | grep -qx -- -; then packages_all; return 0; fi
  # shellcheck disable=SC2086 # BUCK2 is a command and its arguments
  $BUCK2 cquery "rdeps(simple//..., set($(printf 'simple//%s: ' $owners)))" --target-platforms toolchains//:linux_release 2> /dev/null \
    | sed -nE 's#^simple//([^:]*):.*#\1#p' | sort -u
}

# shard COUNT: packages on stdin into COUNT shards, balanced by their C files; prints "SHARD PACKAGE"
shard() {
  awk -v count="$1" 'NR == FNR { if ($2 != "-") weight[$2]++; next }
    { name[++n] = $0; size[n] = 1 + weight[$0] }
    END {
      for (i = 1; i <= n; i++) for (j = i + 1; j <= n; j++) if (size[j] > size[i]) { t = size[i]; size[i] = size[j]; size[j] = t; t = name[i]; name[i] = name[j]; name[j] = t }
      for (i = 1; i <= n; i++) { best = 1; for (s = 2; s <= count; s++) if (load[s] < load[best]) best = s; load[best] += size[i]; print best, name[i] }
    }' <(git ls-files '*.c' | grep -v '^gate/' | paste - <(git ls-files '*.c' | grep -v '^gate/' | owner) | awk '{ print $1, $2 }') -
}

matrix() {
  local count="$1" list
  list="$(cat)"
  [ -n "$list" ] || { echo '{"include":[]}'; return 0; }
  printf '%s\n' "$list" | shard "$count" | jq -R -s -c --argjson modes "$(printf '%s\n' "${modes[@]}" | jq -R . | jq -s -c .)" '
    [split("\n")[] | select(. != "") | split(" ") | {shard: (.[0] | tonumber), package: .[1]}]
    | group_by(.shard) | map({shard: .[0].shard, packages: (map("simple//" + .package + ":") | join(" "))})
    | {include: [$modes[] as $mode | .[] | {mode: $mode, shard, packages}]}'
}

case "${1:-}" in
  all) [ $# -eq 2 ] || exit 2; packages_all | matrix "$2" ;;
  affected)
    [ $# -eq 3 ] || exit 2
    list="$(affected "$2")"
    total="$(printf '%s' "$list" | grep -c . || true)"
    count=$(( (total + 24) / 25 )); [ "$count" -ge 1 ] || count=1; [ "$count" -le "$3" ] || count="$3"
    printf '%s' "$list" | matrix "$count" ;;
  *) echo "usage: .github/ci/plan.sh all SHARDS | affected BASE MAX" >&2; exit 2 ;;
esac
