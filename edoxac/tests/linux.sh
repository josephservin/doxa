#!/bin/sh
# Build edoxac and run its tests on Linux, in a container (needs Docker). The
# source is copied: nothing is written to this directory.
# Usage: tests/linux.sh [platform, e.g. linux/amd64]
cd "$(dirname "$0")/.." || exit 2
docker build ${1:+--platform "$1"} -q -t edoxac-linux${1:+-$(basename "$1")} - <<'D' || exit 1
FROM ubuntu:25.10
RUN apt-get update -qq && apt-get install -y -qq --no-install-recommends \
    make llvm-21-dev clang-21 libzstd-dev zlib1g-dev libsqlite3-dev libxml2-dev git perl diffutils ca-certificates >/dev/null
D
docker run --rm ${1:+--platform "$1"} -v "$PWD":/source:ro edoxac-linux${1:+-$(basename "$1")} sh -c '
  mkdir /work && cd /source && tar cf - --exclude=build . | tar xf - -C /work && cd /work &&
  make -j"$(nproc)" 2>&1 | grep -E "error|warning: unused|Error" ; sh tests/run.sh | grep -v "^ok"'
