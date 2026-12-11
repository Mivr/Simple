# Simple's worker image for the CI's NativeLink node: the gate's slim image (gate tools/worker-image/Dockerfile) and python3, which the
# gate's bin2c still runs in this gate version. Same rules: the base pinned by digest, the packages by version from the signed Ubuntu
# snapshot of one day, only the packages reach the image, so the gate's tools/worker-image/build.sh gives the same Id each time. That Id
# (the sha256 of the configuration docker save writes) is .github/ci/worker-image/image.id, and the pin the CI checks against is
# [buck2_auto] worker_image in .buckconfig.
FROM ubuntu@sha256:b7521181b30c566b297c6b60a0a59124213353c05552c67c76285ffef2866486 AS fetch
ARG SNAPSHOT=20261210T000000Z
RUN apt-get update -q && apt-get install -y -q --no-install-recommends ca-certificates \
 && apt-get update -q --snapshot "$SNAPSHOT" \
 && mkdir /debs && cd /debs \
 && apt-get download --snapshot "$SNAPSHOT" \
      xz-utils=5.6.1+really5.4.5-1ubuntu0.4 \
      lbzip2=2.5-2.3 \
      unzip=6.0-28ubuntu4.1 \
      zip=3.0-13ubuntu0.3 \
      libxml2=2.9.14+dfsg-1.3ubuntu3.10 \
      libicu74=74.2-1ubuntu3.3 \
      libx11-6=2:1.8.7-1ubuntu0.1 \
      libx11-data=2:1.8.7-1ubuntu0.1 \
      libxcb1=1.15-1ubuntu2 \
      libxau6=1:1.0.9-1build6 \
      libxdmcp6=1:1.1.3-0ubuntu6 \
      libbsd0=0.12.1-1build1.1 \
      python3=3.12.3-0ubuntu2.1 \
      python3-minimal=3.12.3-0ubuntu2.1 \
      python3.12=3.12.3-1ubuntu0.18 \
      python3.12-minimal=3.12.3-1ubuntu0.18 \
      libpython3-stdlib=3.12.3-0ubuntu2.1 \
      libpython3.12-stdlib=3.12.3-1ubuntu0.18 \
      libpython3.12-minimal=3.12.3-1ubuntu0.18 \
      libexpat1=2.6.1-2ubuntu0.9 \
      media-types=10.1.0 \
      netbase=6.4 \
      tzdata=2026f-0ubuntu0.24.04.1 \
      readline-common=8.2-4build1 \
      libreadline8t64=8.2-4build1 \
      libsqlite3-0=3.45.1-1ubuntu2.12

FROM ubuntu@sha256:b7521181b30c566b297c6b60a0a59124213353c05552c67c76285ffef2866486
ARG SOURCE_DATE_EPOCH
RUN --mount=type=bind,from=fetch,source=/debs,target=/debs \
    DEBIAN_FRONTEND=noninteractive SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" dpkg -i /debs/libexpat1_*.deb /debs/libpython3.12-minimal_*.deb /debs/python3.12-minimal_*.deb \
 && DEBIAN_FRONTEND=noninteractive SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" dpkg -i /debs/python3-minimal_*.deb \
 && DEBIAN_FRONTEND=noninteractive SOURCE_DATE_EPOCH="$SOURCE_DATE_EPOCH" dpkg -i /debs/*.deb \
 && find / -xdev -type f -perm /6000 -exec chmod ug-s {} + \
 && find / -xdev -name '__pycache__' -type d -prune -exec rm -rf {} + \
 && rm -rf /usr/share/apport /usr/share/gcc /usr/share/gdb /var/log/* /var/cache/ldconfig/aux-cache /var/cache/debconf/*-old /var/lib/dpkg/*-old /tmp/*
