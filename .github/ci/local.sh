#!/usr/bin/env bash
# .github/ci/local.sh MODE PATTERN...: build and test PATTERN for toolchains//:linux_MODE with the pinned Buck2 ($BUCK2_BIN through
# gate/tools/buck2), inside Simple's worker image ($SIMPLE_IMAGE, from image.sh), with every action on the prelude's local platform: Buck2
# runs each action itself, in that image, with no farm and no sandbox. Hosted, not evidence: a local action can read files it does not
# declare. Everything but the test runs (<name>_results) builds first with all processors; the test runs then build $TEST_JOBS at a time
# (default 2), so a test's fixed 10 s limit is not spent waiting for a processor. Prints the --show-full-output listing on stdout, Buck2's
# console on stderr. The checkout is mounted at its own path, so the listed paths hold outside too. Run from Simple's root.
set -euo pipefail
root="$PWD"
home="$RUNNER_TEMP/home"
mkdir -p "$home"
# shellcheck disable=SC2016 # expanded by the container's shell
exec docker run --rm --init --user "$(id -u):$(id -g)" \
  -e HOME="$home" -e TMPDIR="$home" -e BUCK2_BIN=/opt/buck2 -e GIT_DIR=/nonexistent-for-buck2-identity -e TEST_JOBS="${TEST_JOBS:-2}" \
  -v "$BUCK2_BIN:/opt/buck2:ro" -v /etc/ssl/certs:/etc/ssl/certs:ro -v "$home:$home" -v "$root:$root" -w "$root" \
  "$SIMPLE_IMAGE" bash -c '
    set -uo pipefail
    mode="$1"
    shift
    flags=(-c build.execution_platforms=prelude//platforms:default --target-platforms "toolchains//:linux_$mode" --console simple)
    code=0
    mapfile -t builds < <(gate/tools/buck2 cquery "set($*)" "${flags[@]}" 2> /dev/null | sed -E "s/ \(.*//" | grep -v "_results$")
    if [ "${#builds[@]}" -gt 0 ]; then gate/tools/buck2 build "${flags[@]}" --skip-incompatible-targets "${builds[@]}" > /dev/null || code=$?; fi
    gate/tools/buck2 build "${flags[@]}" -j "$TEST_JOBS" --show-full-output "$@" || code=$?
    gate/tools/buck2 kill > /dev/null 2>&1 || true
    exit "$code"' local "$@"
