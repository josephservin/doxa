#!/bin/sh
# Compile the Fibonacci example (examples/fibonacci.k) with kc.
#
#   examples/fibonacci.sh          build build/fibonacci
#   examples/fibonacci.sh --run    build it and run it
#   examples/fibonacci.sh --ir     also write the LLVM IR to build/fibonacci.ll
#
# The compiler and its runtime are built first if they are missing.
set -e
cd "$(dirname "$0")/.."

if [ ! -x build/kc ] || [ ! -f build/libkrt.a ]; then
  echo "building the compiler (make)..."
  make
fi

echo "kc examples/fibonacci.k -o build/fibonacci"
build/kc examples/fibonacci.k -o build/fibonacci

for arg in "$@"; do
  case "$arg" in
    --ir)
      build/kc examples/fibonacci.k --emit-llvm -o build/fibonacci
      echo "LLVM IR written to build/fibonacci.ll"
      ;;
    --run)
      echo "running build/fibonacci"
      ./build/fibonacci
      ;;
    *)
      echo "usage: $0 [--run] [--ir]" >&2
      exit 2
      ;;
  esac
done
