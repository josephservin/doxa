#!/bin/sh
# Automated tests for the self-hosted `edoxa` package manager (edoxac/tools/edoxa_cli.edoxa).
# Covers:
#   - new / build / run / check / test / tree
#   - sibling edoxac discovery (no EDOXAC env, no edoxac on PATH)
#   - non-destructive edoxa add / remove (comments & extra tables preserved)
#   - unknown flag rejection on edoxa add
#   - SemVer 2.0.0 prerelease precedence (1.0.0-alpha < 1.0.0, != 1.0.0)
#   - git tag resolution (lazy checkout of matching tag only)
#   - actionable dependency conflict diagnostics
#   - [assumes] agreement and paradox detection on composition
set -u
ROOT=$(cd "$(dirname "$0")/.." && pwd)
EDOXA_BIN="$ROOT/build/edoxa"
EDOXAC_BIN="$ROOT/build/edoxac"
[ -x "$EDOXA_BIN" ] || { echo "missing $EDOXA_BIN; run make -C edoxac all"; exit 2; }
[ -x "$EDOXAC_BIN" ] || { echo "missing $EDOXAC_BIN; run make -C edoxac all"; exit 2; }

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
export EDOXA_HOME="$TMP/edoxa_home"
pass=0; fail=0

ok()   { pass=$((pass + 1)); printf 'ok    %s\n' "$1"; }
bad()  { fail=$((fail + 1)); printf 'FAIL  %s: %s\n' "$1" "$2"; }

# 1. new / run / sibling edoxac discovery (empty PATH except basics, no EDOXAC)
(
  cd "$TMP" || exit 1
  env -i HOME="$TMP" EDOXA_HOME="$EDOXA_HOME" PATH="/usr/bin:/bin" "$EDOXA_BIN" new app >/dev/null
  cd app || exit 1
  out=$(env -i HOME="$TMP" EDOXA_HOME="$EDOXA_HOME" PATH="/usr/bin:/bin" "$EDOXA_BIN" run 2>&1)
  [ "$out" = "Hello from app!" ]
) && ok "new_run_sibling_edoxac" || bad "new_run_sibling_edoxac" "failed to create/run app via sibling edoxac"

# 2. unknown flag rejection on edoxa add
(
  cd "$TMP/app" || exit 1
  out=$("$EDOXA_BIN" add foo --bogus 2>&1)
  rc=$?
  [ "$rc" -ne 0 ] && echo "$out" | grep -q "unknown option for edoxa add: --bogus"
) && ok "add_unknown_flag" || bad "add_unknown_flag" "did not reject --bogus"

# 3. non-destructive add / remove preserving comments and [assumes]
mkdir -p "$TMP/lib_a/src"
cat > "$TMP/lib_a/edoxa.toml" <<'EOF'
[package]
name = "lib_a"
version = "1.0.0"

[dependencies]

[assumes]
currency = "MXN"
EOF
cat > "$TMP/lib_a/src/lib_a.edoxa" <<'EOF'
module lib_a.
func currency_code string.
currency_code = "MXN".
EOF

cat > "$TMP/app/edoxa.toml" <<'EOF'
# top comment
[package]
name = "app"
version = "0.1.0"
main = "src/app.edoxa"

[dependencies]
# keep this comment

[assumes]
currency = "MXN"
EOF

(
  cd "$TMP/app" || exit 1
  "$EDOXA_BIN" add lib_a --path "$TMP/lib_a" >/dev/null
  grep -q "# top comment" edoxa.toml &&
  grep -q "# keep this comment" edoxa.toml &&
  grep -q 'currency = "MXN"' edoxa.toml &&
  grep -q "lib_a = { path =" edoxa.toml &&
  "$EDOXA_BIN" remove lib_a >/dev/null &&
  grep -q "# top comment" edoxa.toml &&
  grep -q "# keep this comment" edoxa.toml &&
  grep -q 'currency = "MXN"' edoxa.toml &&
  ! grep -q "lib_a = { path =" edoxa.toml
) && ok "nondestructive_add_remove" || bad "nondestructive_add_remove" "comments or [assumes] lost"

# 4. [assumes] paradox detection
mkdir -p "$TMP/lib_usd/src"
cat > "$TMP/lib_usd/edoxa.toml" <<'EOF'
[package]
name = "lib_usd"
version = "1.0.0"

[dependencies]

[assumes]
currency = "USD"
EOF
cat > "$TMP/lib_usd/src/lib_usd.edoxa" <<'EOF'
module lib_usd.
EOF

(
  cd "$TMP/app" || exit 1
  out=$("$EDOXA_BIN" add lib_usd --path "$TMP/lib_usd" 2>&1)
  rc=$?
  [ "$rc" -ne 0 ] &&
  echo "$out" | grep -q "paradox:" &&
  echo "$out" | grep -q "currency" &&
  echo "$out" | grep -q "MXN" &&
  echo "$out" | grep -q "USD"
) && ok "paradox_detection" || bad "paradox_detection" "did not report paradox on currency mismatch"

# 5. SemVer 2.0.0 prerelease precedence (1.0.0-alpha must NOT satisfy =1.0.0 or ^1.0.0)
mkdir -p "$TMP/lib_pre/src"
cat > "$TMP/lib_pre/edoxa.toml" <<'EOF'
[package]
name = "lib_pre"
version = "1.0.0-alpha"

[dependencies]
EOF
cat > "$TMP/lib_pre/src/lib_pre.edoxa" <<'EOF'
module lib_pre.
EOF

mkdir -p "$TMP/app_pre/src"
cat > "$TMP/app_pre/edoxa.toml" <<EOF
[package]
name = "app_pre"
version = "0.1.0"
main = "src/app_pre.edoxa"

[dependencies]
lib_pre = { path = "$TMP/lib_pre", version = "=1.0.0" }
EOF
cat > "$TMP/app_pre/src/app_pre.edoxa" <<'EOF'
module app_pre.
type main o.
main :- print "ok\n".
EOF

(
  cd "$TMP/app_pre" || exit 1
  out=$("$EDOXA_BIN" fetch 2>&1)
  rc=$?
  [ "$rc" -ne 0 ] && echo "$out" | grep -q "lib_pre"
) && ok "semver_prerelease_reject" || bad "semver_prerelease_reject" "1.0.0-alpha wrongly matched =1.0.0"

cat > "$TMP/app_pre/edoxa.toml" <<EOF
[package]
name = "app_pre"
version = "0.1.0"
main = "src/app_pre.edoxa"

[dependencies]
lib_pre = { path = "$TMP/lib_pre", version = ">=1.0.0-alpha, <1.0.0" }
EOF
(
  cd "$TMP/app_pre" || exit 1
  "$EDOXA_BIN" fetch >/dev/null 2>&1
) && ok "semver_prerelease_accept" || bad "semver_prerelease_accept" "1.0.0-alpha failed >=1.0.0-alpha, <1.0.0"

# 6. Actionable dependency conflict diagnostic
mkdir -p "$TMP/shared_v1/src" "$TMP/shared_v2/src" "$TMP/mid/src" "$TMP/app_c/src"
cat > "$TMP/shared_v1/edoxa.toml" <<'EOF'
[package]
name = "shared"
version = "1.0.0"
[dependencies]
EOF
cat > "$TMP/shared_v1/src/shared.edoxa" <<'EOF'
module shared.
EOF
cat > "$TMP/shared_v2/edoxa.toml" <<'EOF'
[package]
name = "shared"
version = "2.0.0"
[dependencies]
EOF
cat > "$TMP/shared_v2/src/shared.edoxa" <<'EOF'
module shared.
EOF
cat > "$TMP/mid/edoxa.toml" <<EOF
[package]
name = "mid"
version = "1.0.0"
[dependencies]
shared = { path = "$TMP/shared_v2", version = "^2.0.0" }
EOF
cat > "$TMP/mid/src/mid.edoxa" <<'EOF'
module mid.
EOF
cat > "$TMP/app_c/edoxa.toml" <<EOF
[package]
name = "app_c"
version = "0.1.0"
main = "src/app_c.edoxa"
[dependencies]
shared = { path = "$TMP/shared_v1", version = "^1.0.0" }
mid = { path = "$TMP/mid", version = "^1.0.0" }
EOF
cat > "$TMP/app_c/src/app_c.edoxa" <<'EOF'
module app_c.
type main o.
main :- print "ok\n".
EOF

(
  cd "$TMP/app_c" || exit 1
  out=$("$EDOXA_BIN" fetch 2>&1)
  rc=$?
  [ "$rc" -ne 0 ] &&
  echo "$out" | grep -q "dependency 'shared' conflict" &&
  echo "$out" | grep -q "mid"
) && ok "conflict_diagnostic" || bad "conflict_diagnostic" "conflict message missing package/requester"

# 7. Lazy git tag checkout (only matching tag is checked out)
mkdir -p "$TMP/gitdep/src" "$TMP/app_git/src"
(
  cd "$TMP/gitdep" || exit 1
  git init -q
  git config user.email "test@example.invalid"
  git config user.name "Test"
  for v in 1.0.0 2.0.0 3.0.0; do
    cat > edoxa.toml <<EOF
[package]
name = "gitdep"
version = "$v"
[dependencies]
EOF
    echo "module gitdep." > src/gitdep.edoxa
    git add -A
    git commit -qm "v$v"
    git tag "v$v"
  done
)
cat > "$TMP/app_git/edoxa.toml" <<EOF
[package]
name = "app_git"
version = "0.1.0"
main = "src/app_git.edoxa"
[dependencies]
gitdep = { git = "$TMP/gitdep", version = "^1.0.0" }
EOF
cat > "$TMP/app_git/src/app_git.edoxa" <<'EOF'
module app_git.
type main o.
main :- print "ok\n".
EOF
(
  cd "$TMP/app_git" || exit 1
  "$EDOXA_BIN" fetch >/dev/null 2>&1 &&
  grep -q 'version = "1.0.0"' edoxa.lock &&
  n=$(ls -1 "$EDOXA_HOME/checkouts" | wc -l | tr -d ' ')
  [ "$n" = "1" ]
) && ok "lazy_git_tag_checkout" || bad "lazy_git_tag_checkout" "expected exactly 1 checkout for ^1.0.0"

# checks (check, never): the limit of time, --no-checks, and a module without main
cat > "$TMP/loop.edoxa" <<'EOF'
module loop.
type count  int -> o.
count N :- M is N + 1, count M.
check "it ends" :- count 1.
main :- print "ok\n".
EOF
echo 'module nomain. check "one is two" :- 1 = 2.' > "$TMP/nomain.edoxa"
out=$("$EDOXAC_BIN" "$TMP/loop.edoxa" --check --check-seconds 1 2>&1)
case "$out" in
*"loop.edoxa:4: error: the check stopped: it took more than 1 seconds"*) ok "check_seconds" ;;
*) bad "check_seconds" "$out" ;;
esac
out=$("$EDOXAC_BIN" "$TMP/loop.edoxa" --no-checks -o "$TMP/loop" --run 2>&1)
[ "$out" = ok ] && ok "no_checks" || bad "no_checks" "$out"
out=$("$EDOXAC_BIN" "$TMP/nomain.edoxa" --check 2>&1)
case "$out" in
*"nomain.edoxa:1: error: check failed: one is two"*) ok "check_without_main" ;;
*) bad "check_without_main" "$out" ;;
esac

echo "$pass passed, $fail failed"
[ "$fail" = 0 ]
