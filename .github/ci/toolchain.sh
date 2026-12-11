#!/usr/bin/env bash
# .github/ci/toolchain.sh: build the pinned toolchain trees (toolchains//:llvm, :sysroot) on this runner's node, then stop the node and drop
# the downloaded archives from its cache. What stays (about 0.6 GB: the unpacked trees and the action results that made them) is saved
# with GitHub's cache, so the build jobs neither download nor unpack the 1.6 GB LLVM release. Run from Simple's root after setup.sh.
set -euo pipefail
"$BUCK2_AUTO" build toolchains//:llvm toolchains//:sysroot --console simple
"$BUCK2_AUTO" --stop
for sha in $(sed -nE 's/^ *sha256 = "([0-9a-f]{64})",$/\1/p' gate/toolchains/BUCK); do
  find "$BUCK2_AUTO_STATE/cas" -name "$sha-*" -print -delete
done
rm -rf "$BUCK2_AUTO_STATE/work" "$BUCK2_AUTO_STATE/cas.tmp" "$BUCK2_AUTO_STATE/ac.tmp"
du -sh "$BUCK2_AUTO_STATE/cas" "$BUCK2_AUTO_STATE/ac"
