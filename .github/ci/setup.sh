#!/usr/bin/env bash
# .github/ci/setup.sh: prepare a GitHub-hosted runner to build Simple. Run from the root of a checkout of the pushed commit.
#   - gate/ (the submodule) at the commit Simple pins, fetched shallow;
#   - the gate's tools/buck2-auto and its helpers at the commit in .github/ci/gate-tools (newer than the submodule; they run Buck2 the same way);
#   - the pinned Buck2 client (tools/buck2-install checks its sha256 against gate/tools/buck2.version as well).
# Writes BUCK2_BIN, BUCK2_AUTO, BUCK2 and the node's settings to $GITHUB_ENV.
set -euo pipefail
gate_repo=https://github.com/Mivr/c-rigor-gate
submodule="$(git ls-tree HEAD gate | awk '{ print $3 }')"
rm -rf gate && mkdir gate
git -C gate init -q && git -C gate fetch -q --depth 1 "$gate_repo" "$submodule" && git -C gate checkout -q FETCH_HEAD
tools="$RUNNER_TEMP/gate-tools"
rm -rf "$tools" && mkdir -p "$tools"
git -C "$tools" init -q && git -C "$tools" fetch -q --depth 1 "$gate_repo" "$(tr -d '[:space:]' < .github/ci/gate-tools)" && git -C "$tools" checkout -q FETCH_HEAD
cmp -s "$tools/tools/buck2.version" gate/tools/buck2.version || { echo "setup: the gate tools pin another Buck2 than gate/ does" >&2; exit 1; }
"$tools/tools/buck2-install" "$RUNNER_TEMP/buck2"
{
  echo "BUCK2_BIN=$RUNNER_TEMP/buck2"
  echo "BUCK2_AUTO=$tools/tools/buck2-auto"
  echo "BUCK2=gate/tools/buck2"
  echo "BUCK2_AUTO_STATE=$RUNNER_TEMP/buck2-auto"
  echo "TMPDIR=$RUNNER_TEMP"
} >> "$GITHUB_ENV"
