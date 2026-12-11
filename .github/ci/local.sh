#!/usr/bin/env bash
# .github/ci/local.sh ARGS...: buck2 build ARGS with the pinned Buck2 ($BUCK2_BIN through gate/tools/buck2), inside Simple's worker image
# ($SIMPLE_IMAGE, from image.sh), with every action on the prelude's local platform: Buck2 runs each action itself, in that image, with no
# farm and no sandbox. Hosted, not evidence: a local action can read files it does not declare. The checkout is mounted at its own path, so
# the paths of --show-full-output hold outside too. Run from Simple's root; Buck2's daemon stops before the container does.
set -euo pipefail
root="$PWD"
home="$RUNNER_TEMP/home"
mkdir -p "$home"
# shellcheck disable=SC2016 # expanded by the container's shell
exec docker run --rm --init --user "$(id -u):$(id -g)" \
  -e HOME="$home" -e TMPDIR="$home" -e BUCK2_BIN=/opt/buck2 -e GIT_DIR=/nonexistent-for-buck2-identity \
  -v "$BUCK2_BIN:/opt/buck2:ro" -v /etc/ssl/certs:/etc/ssl/certs:ro -v "$home:$home" -v "$root:$root" -w "$root" \
  "$SIMPLE_IMAGE" bash -c '
    code=0
    gate/tools/buck2 build -c build.execution_platforms=prelude//platforms:default "$@" || code=$?
    gate/tools/buck2 kill > /dev/null 2>&1 || true
    exit "$code"' local "$@"
