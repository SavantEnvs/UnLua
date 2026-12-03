#!/usr/bin/env bash
#
# mayhem/build.sh — UnLua's engine-independent code: the vendored Lua 5.4.4 VM and the three bundled
# Lua C extensions (LuaProtobuf pb.cpp, LuaRapidjson, LuaSocket mime.cpp). The rest of UnLua needs
# the Unreal Engine source tree and UBT, which are not buildable here.
#
# Lua is compiled AS C++ (LUA_COMPILE_AS_CPP=1), as UnLua's Lua.Build.cs does: the extensions include
# UnLua/Public/lua.hpp, which only drops extern "C" in that mode, and Lua errors become C++ exceptions.
# Produces, under /mayhem:  fuzz_<t> + fuzz_<t>-standalone (ASan+UBSan, DWARF 3) for each harness,
# and mayhem/build/unlua_host (normal flags) for build-time descriptor generation and test.sh.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"
L=Plugins/UnLua/Source/ThirdParty/Lua/lua-5.4.4/src
E=Plugins/UnLuaExtensions
H=mayhem/harnesses
B=mayhem/build            # gitignored by mayhem/.gitignore
mkdir -p "$B/fuzz" "$B/sa" "$B/host"

LUA_SRCS=$(ls "$L"/*.c | grep -v -e '/lua\.c$' -e '/luac\.c$' -e '/onelua\.c$' -e '/ltests\.c$')
EXT_SRCS="$E/LuaProtobuf/Source/src/pb.cpp $(ls "$E"/LuaRapidjson/Source/src/*.cpp) $E/LuaSocket/Source/src/mime.cpp"
DEFS=(-DLUA_COMPILE_AS_CPP=1 -DLUA_USE_LINUX -DLUA_LIB
      "-DEXTENSION_NAMESPACE_BEGIN=namespace UnLuaExtensions { namespace LuaSocket {"
      "-DEXTENSION_NAMESPACE_END=}}")
INCS=(-I"$L" -IPlugins/UnLua/Source/UnLua/Public -I"$E/LuaRapidjson/Source/include"
      -I"$E/LuaRapidjson/Source/src" -I"$E/LuaSocket/Source/src" -I"$E/LuaProtobuf/Source/src")

# compile_all <outdir> <flags...>: every Lua/extension source -> <outdir>/<name>.o, in parallel.
compile_all() {
  local out="$1"; shift
  local -a flags=("$@")
  local pids=() n=0 f o
  for f in $LUA_SRCS $EXT_SRCS; do
    o="$out/$(basename "$f").o"
    "$CXX" -x c++ -std=c++17 -w "${flags[@]}" "${DEFS[@]}" "${INCS[@]}" -c "$f" -o "$o" &
    pids+=($!); n=$((n + 1))
    if [ "$n" -ge "$MAYHEM_JOBS" ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); n=$((n - 1)); fi
  done
  for p in "${pids[@]}"; do wait "$p"; done
  rm -f "$out/libunlua.a"
  ar rcs "$out/libunlua.a" $(ls "$out"/*.o | grep -v "/h_[^/]*\.o$")
}

# 1) Normal-flags build: the host interpreter (functional oracle + descriptor generator).
# shellcheck disable=SC2086
compile_all "$B/host" -O1 $COVERAGE_FLAGS
# shellcheck disable=SC2086
"$CXX" -std=c++17 -O1 $COVERAGE_FLAGS "${DEFS[@]}" "${INCS[@]}" "$H/unlua_host.cc" "$B/host/libunlua.a" \
  -ldl -lm -o "$B/unlua_host"

# 2) Schema for fuzz_pb_decode, compiled by the bundled protoc.lua.
LUA_PATH="$E/LuaProtobuf/Content/Script/?.lua;;" \
  "$B/unlua_host" mayhem/tests/gen_desc.lua "$H/fuzz.proto" "$B/pb_desc.h" "$B/fuzz.pb"

# 3) Sanitized build of the VM + extensions, then each harness twice. The libFuzzer set also carries
#    SanCov (fuzzer-no-link) so the fuzzer sees edges in the project, not just the harness; the
#    standalone set is the same code without SanCov, linkable with no fuzzer runtime.
COV_FLAGS="${LIB_FUZZING_ENGINE//-fsanitize=fuzzer/-fsanitize=fuzzer-no-link}"
# shellcheck disable=SC2086
compile_all "$B/fuzz" -O1 $SANITIZER_FLAGS $DEBUG_FLAGS $COV_FLAGS
# shellcheck disable=SC2086
compile_all "$B/sa" -O1 $SANITIZER_FLAGS $DEBUG_FLAGS
# shellcheck disable=SC2086
"$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS -c mayhem/lsan_off.cc -o "$B/lsan_off.o"
# shellcheck disable=SC2086
"$CC" $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"
for t in lua_script pb_decode pb_load pb_slice rapidjson_decode rapidjson_schema mime_codec; do
  # shellcheck disable=SC2086
  "$CXX" -std=c++17 -O1 $SANITIZER_FLAGS $DEBUG_FLAGS $COV_FLAGS "${DEFS[@]}" "${INCS[@]}" -I"$B" \
    -c "$H/fuzz_$t.cc" -o "$B/fuzz/h_$t.o"
  # shellcheck disable=SC2086
  "$CXX" -std=c++17 -O1 $SANITIZER_FLAGS $DEBUG_FLAGS "${DEFS[@]}" "${INCS[@]}" -I"$B" \
    -c "$H/fuzz_$t.cc" -o "$B/sa/h_$t.o"
  # shellcheck disable=SC2086
  "$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$B/fuzz/h_$t.o" "$B/lsan_off.o" \
    "$B/fuzz/libunlua.a" -ldl -lm -o "/mayhem/fuzz_$t"
  # shellcheck disable=SC2086
  "$CXX" $SANITIZER_FLAGS $DEBUG_FLAGS "$B/standalone_main.o" "$B/sa/h_$t.o" "$B/lsan_off.o" \
    "$B/sa/libunlua.a" -ldl -lm -o "/mayhem/fuzz_$t-standalone"
done
