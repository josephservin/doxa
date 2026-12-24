#!/bin/sh
# The libraries that a static LLVM needs (llvm-config --system-libs), as static
# archives where there are some, so that edoxac does not depend on where they were
# installed. The libraries of the system itself stay as they are: libm, libc,
# libpthread, libdl, librt, and on macOS those in /usr/lib (libz, libxml2).
# Usage: tools/static-libs.sh <llvm-config>
LC=${1:-llvm-config}
dirs="$($LC --libdir) /opt/homebrew/lib /usr/local/lib /usr/lib/$(uname -m)-linux-gnu /usr/lib64 /usr/lib"
archive() { # name -> path of lib<name>.a, if there is one outside the system's own
  for d in $dirs; do
    if [ -f "$d/lib$1.a" ]; then
      echo "$d/lib$1.a"
      return
    fi
  done
}
for w in $($LC --link-static --system-libs); do
  case $w in
  -lm | -lc | -lpthread | -ldl | -lrt) echo "$w" ;;
  -l*)
    a=$(archive "${w#-l}")
    if [ "$(uname)" = Darwin ] && [ -e "/usr/lib/lib${w#-l}.dylib" -o -e "$(xcrun --show-sdk-path 2>/dev/null)/usr/lib/lib${w#-l}.tbd" ]; then
      echo "$w" # macOS has it
    else
      echo "${a:-$w}"
    fi
    ;;
  /*)
    # a library by its path, e.g. /opt/homebrew/lib/libz3.dylib: its archive, or
    # nothing if it has none (the linker drops it if no code uses it)
    base=$(basename "$w" | sed 's/^lib//; s/\.dylib$//; s/\.so.*$//; s/\.[0-9.]*$//')
    a=$(archive "$base")
    echo "${a:-$w}"
    ;;
  *) echo "$w" ;;
  esac
done | tr '\n' ' '
