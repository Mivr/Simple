#!/usr/bin/env bash
# .github/ci/image.sh: load Simple's worker image (.github/ci/worker-image) for the node and name it in BUCK2_AUTO_IMAGE.
# The pin is [buck2_auto] worker_image of .buckconfig at BUCK2_AUTO_PIN_REF, a protected branch set in .github/workflows/ci.yml, never that of
# the commit being built. The image comes from the pre-release ci-worker-image-<first 12 hex of the pin>. The gate's tools/buck2-auto then
# checks the content that docker saves against the same pin before the node runs it, so neither the release nor its name is trusted.
set -euo pipefail
ref="${BUCK2_AUTO_PIN_REF:?set in .github/workflows/ci.yml}"
git -c gc.auto=0 -c maintenance.auto=false fetch -q --depth 1 "https://github.com/${GITHUB_REPOSITORY}" "+${ref#origin/}:refs/remotes/$ref"
pin="$(git show "$ref:.buckconfig" | awk '/^\[/ { on = ($1 == "[buck2_auto]") } on && $1 == "worker_image" { print $3 }')"
[[ "$pin" =~ ^sha256:[0-9a-f]{64}$ ]] || { echo "image: no [buck2_auto] worker_image in .buckconfig at $ref" >&2; exit 1; }
hex="${pin#sha256:}"
hex="${hex:0:12}"
url="https://github.com/${GITHUB_REPOSITORY}/releases/download/ci-worker-image-$hex"
curl -fsSL --retry 3 --max-time 600 -o "$RUNNER_TEMP/worker-image.tar.zst" "$url/worker-image.tar.zst"
zstd -q -dc "$RUNNER_TEMP/worker-image.tar.zst" | docker load -q
rm -f "$RUNNER_TEMP/worker-image.tar.zst"
echo "BUCK2_AUTO_IMAGE=simple-worker:$hex" >> "$GITHUB_ENV"
