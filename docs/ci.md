# Hosted CI: hosted, not evidence

`.github/workflows/ci.yml` builds and tests Simple on GitHub-hosted runners. Every job name ends in "(hosted, not evidence)".

- Plain Buck2, the pinned client of `gate/tools/buck2.version`, runs every action itself on the prelude's local platform, inside Simple's
  worker image (`.github/ci/worker-image`). There is no farm, no remote cache and no sandbox: an action can read files it does not
  declare, so a green hosted run says only that the build and its tests passed on that runner.
- The evidence at merge is the farm's required check. A hosted result never replaces it.
- The image is the one pinned in `.github/ci/worker-image/image.id` on `wave5` (`SIMPLE_PIN_REF`), never the pin of the commit being built.
  `.github/ci/image.sh` checks the release's configuration digest and every layer against that pin before docker loads it.
- Each job downloads the toolchain archives itself; Buck2 checks each against the sha256 and size in `gate/toolchains/BUCK`.
- `task/**` and `ci/**` build the affected packages; `wave5`, `main` and `ci/*-all` build every package in 16 shards per mode
  (`.github/ci/plan.sh`). Each job prints its wall time, disk and peak memory.
