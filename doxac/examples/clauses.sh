#!/bin/sh
# Compile the clauses example (examples/clauses.doxa) with doxac.
#
#   examples/clauses.sh          build build/clauses
#   examples/clauses.sh --run    build it and run it
#   examples/clauses.sh --ir     also write the LLVM IR to build/clauses.ll
#
# The compiler and its runtime are built first if they are missing.
set -e
cd "$(dirname "$0")/.."

if [ ! -x build/doxac ] || [ ! -f build/libdoxart.a ]; then
  echo "building the compiler (make)..."
  make
fi

echo "doxac examples/clauses.doxa -o build/clauses"
build/doxac examples/clauses.doxa -o build/clauses

for arg in "$@"; do
  case "$arg" in
    --ir)
      build/doxac examples/clauses.doxa --emit-llvm -o build/clauses
      echo "LLVM IR written to build/clauses.ll"
      ;;
    --run)
      echo "running build/clauses"
      ./build/clauses
      ;;
    *)
      echo "usage: $0 [--run] [--ir]" >&2
      exit 2
      ;;
  esac
done
