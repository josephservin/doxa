#!/bin/sh
# A package for Linux (make dist), built in a container that has LLVM and tested
# in one that has only a C++ compiler (needs Docker). The source is copied:
# only build/linux-dist is written to, where the package is left.
# Usage: tests/linux-dist.sh [platform, e.g. linux/amd64]
cd "$(dirname "$0")/.." || exit 2
OUT=$PWD/build/linux-dist${1:+-$(basename "$1")}
mkdir -p "$OUT"
tag=${1:+-$(basename "$1")}
docker build ${1:+--platform "$1"} -q -t edoxac-linux$tag - <<'D' > /dev/null || exit 1
FROM ubuntu:25.10
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends \
    make llvm-21-dev clang-21 libzstd-dev zlib1g-dev libxml2-dev git perl diffutils ca-certificates >/dev/null
D
docker build ${1:+--platform "$1"} -q -t edoxa-user$tag - <<'D' > /dev/null || exit 1
FROM ubuntu:25.10
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends g++ >/dev/null
D
docker run --rm ${1:+--platform "$1"} -v "$PWD":/source:ro -v "$OUT":/out edoxac-linux$tag sh -c '
  mkdir /work && cd /source && tar cf - --exclude=build . | tar xf - -C /work && cd /work &&
  make -s -j"$(nproc)" dist LLVM_CONFIG=/usr/lib/llvm-21/bin/llvm-config VERSION='"$(git describe --tags --always --dirty 2>/dev/null || echo dev)"' > /out/build.log 2>&1 &&
  cp build/edoxa-*.tar.gz /out/' || { tail -20 "$OUT/build.log"; exit 1; }
PKG=$(ls -t "$OUT"/edoxa-*.tar.gz | head -1)
echo "package: $PKG ($(du -h "$PKG" | cut -f1))"
docker run --rm ${1:+--platform "$1"} -v "$PWD":/source:ro -v "$OUT":/out edoxa-user$tag sh -c '
  mkdir /work && cd /source && tar cf - tests/dist.sh | tar xf - -C /work && cd /work &&
  sh tests/dist.sh "/out/'"$(basename "$PKG")"'"'
