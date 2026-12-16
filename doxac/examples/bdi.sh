#!/bin/sh
# Compile the BDI example (desires as goal formulas, intentions) (examples/bdi.doxa) with doxac.
#
#   examples/bdi.sh          build build/bdi
#   examples/bdi.sh --run    build it and run it
#   examples/bdi.sh --ir     also write the LLVM IR to build/bdi.ll
#
# The compiler and its runtime are built first if they are missing.
set -e
cd "$(dirname "$0")/.."

if [ ! -x build/doxac ] || [ ! -f build/libdoxart.a ]; then
  echo "building the compiler (make)..."
  make
fi

echo "doxac examples/bdi.doxa -o build/bdi"
build/doxac examples/bdi.doxa -o build/bdi

for arg in "$@"; do
  case "$arg" in
    --ir)
      build/doxac examples/bdi.doxa --emit-llvm -o build/bdi
      echo "LLVM IR written to build/bdi.ll"
      ;;
    --run)
      echo "running build/bdi"
      ./build/bdi
      ;;
    *)
      echo "usage: $0 [--run] [--ir]" >&2
      exit 2
      ;;
  esac
done
