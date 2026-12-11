#!/usr/bin/env bash
# .github/ci/image.sh: load Simple's worker image (.github/ci/worker-image) and name it in SIMPLE_IMAGE.
# The pin is .github/ci/worker-image/image.id at SIMPLE_PIN_REF, a protected branch set in .github/workflows/ci.yml, never that of the commit
# being built. The image comes from the pre-release ci-worker-image-<first 12 hex of the pin>; before docker loads it, its configuration must
# have the pinned digest and every layer the content that configuration names, so neither the release nor its name is trusted.
set -euo pipefail
ref="${SIMPLE_PIN_REF:?set in .github/workflows/ci.yml}"
git -c gc.auto=0 -c maintenance.auto=false fetch -q --depth 1 "https://github.com/${GITHUB_REPOSITORY}" "+refs/heads/$ref:refs/remotes/pin/$ref"
pin="$(git show "refs/remotes/pin/$ref:.github/ci/worker-image/image.id" | tr -d '[:space:]')"
[[ "$pin" =~ ^sha256:[0-9a-f]{64}$ ]] || { echo "image: no image digest in .github/ci/worker-image/image.id at $ref" >&2; exit 1; }
hex="${pin#sha256:}"
hex="${hex:0:12}"
tar="$RUNNER_TEMP/worker-image.tar"
curl -fsSL --retry 3 --max-time 600 "https://github.com/${GITHUB_REPOSITORY}/releases/download/ci-worker-image-$hex/worker-image.tar.zst" \
  | zstd -q -dc > "$tar"

# layer TAR MEMBER: the uncompressed content of a layer of a saved image
layer() {
  case "$(tar -xOf "$1" "$2" | head -c 4 | od -An -tx1 | tr -d ' \n')" in
    1f8b*) tar -xOf "$1" "$2" | gzip -dc ;;
    28b52ffd) tar -xOf "$1" "$2" | zstd -dc ;;
    *) tar -xOf "$1" "$2" ;;
  esac
}

names="$(tar -tf "$tar" | sed -E 's#/+#/#g; s#^(\./)+##; s#/$##')"
[ -z "$(printf '%s\n' "$names" | sort | uniq -d)" ] || { echo "image: a name is twice in the saved image" >&2; exit 1; }
! printf '%s\n' "$names" | grep -qE '^/|(^|/)\.\.(/|$)' || { echo "image: a name of the saved image leaves it" >&2; exit 1; }
manifest="$(tar -xOf "$tar" manifest.json)"
[ "$(jq length <<< "$manifest")" = 1 ] || { echo "image: the saved image holds more than one image" >&2; exit 1; }
config="$(jq -r '.[0].Config' <<< "$manifest")"
[ "sha256:$(tar -xOf "$tar" "$config" | sha256sum | cut -c1-64)" = "$pin" ] || { echo "image: the release is not the pinned image $pin" >&2; exit 1; }
mapfile -t layers < <(jq -r '.[0].Layers[]' <<< "$manifest")
mapfile -t diffs < <(tar -xOf "$tar" "$config" | jq -r '.rootfs.diff_ids[]')
[ "${#layers[@]}" -gt 0 ] && [ "${#layers[@]}" = "${#diffs[@]}" ] || { echo "image: layers and diff_ids differ in number" >&2; exit 1; }
for i in "${!layers[@]}"; do
  [ "sha256:$(layer "$tar" "${layers[$i]}" | sha256sum | cut -c1-64)" = "${diffs[$i]}" ] || { echo "image: layer $i is not the pinned content" >&2; exit 1; }
done
docker load -q < "$tar"
rm -f "$tar"
id="$(docker image inspect -f '{{.Id}}' "simple-worker:$hex")"
echo "image: simple-worker:$hex, configuration $pin, image id $id"
echo "SIMPLE_IMAGE=simple-worker:$hex" >> "$GITHUB_ENV"
