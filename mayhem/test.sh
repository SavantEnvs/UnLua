#!/usr/bin/env bash
#
# mayhem/test.sh — known-answer tests for the engine-independent UnLua code (vendored Lua 5.4.4,
# LuaProtobuf, LuaRapidjson, LuaSocket mime). Runs mayhem/tests/kat.lua under unlua_host (built by
# build.sh with normal flags) and compares each "<name>=<value>" line with mayhem/tests/kat.expected.
# UnLua's own test suite (UnLuaTestSuite) runs only inside Unreal Engine.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

HOST=mayhem/build/unlua_host
if [ ! -x "$HOST" ] || [ ! -f mayhem/build/fuzz.pb ]; then
  echo "test.sh: $HOST or mayhem/build/fuzz.pb missing — run mayhem/build.sh first" >&2
  emit_ctrf "unlua-kat" 0 1
  exit 1
fi

actual=$("$HOST" mayhem/tests/kat.lua mayhem/build/fuzz.pb 2>&1)
passed=0 failed=0
while IFS= read -r line; do
  [ -n "$line" ] || continue
  if grep -qxF -- "$line" <<<"$actual"; then
    passed=$((passed + 1))
  else
    failed=$((failed + 1))
    echo "FAIL: expected '$line'" >&2
  fi
done < mayhem/tests/kat.expected
[ "$failed" -eq 0 ] || { echo "--- actual output:" >&2; echo "$actual" >&2; }
emit_ctrf "unlua-kat" "$passed" "$failed"
