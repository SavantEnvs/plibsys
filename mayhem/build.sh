#!/usr/bin/env bash
# mayhem/build.sh — build plibsys's fuzz harnesses (sanitized) and its own unit tests (normal flags).
# Runs in the commit image as `mayhem` in /mayhem; re-runnable and offline (no fetches).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export CC CXX

# plibsys calls callbacks through cast function pointers by design (p_tree_new wraps a PCompareFunc
# as a PCompareDataFunc; the crypto-hash table stores typed create/update functions as void* (*)(void)).
# clang's -fsanitize=function flags that on every input, so only that one UBSan check is relaxed;
# ASan and the rest of UBSan stay on and halting. Empty SANITIZER_FLAGS stays empty.
[ -z "$SANITIZER_FLAGS" ] || SANITIZER_FLAGS="$SANITIZER_FLAGS -fno-sanitize=function"

cd "$SRC"
FUZZ_BUILD="$SRC/mayhem/build-fuzz"
TEST_BUILD="$SRC/mayhem/build-tests"
OBJ="$SRC/mayhem/obj"
TARGETS="fuzz_inifile fuzz_socketaddress fuzz_string fuzz_cryptohash fuzz_tree"

# 1) The library itself, instrumented with the sanitizers + coverage, static archive only used.
#    -fsanitize=fuzzer-no-link gives libFuzzer edge coverage on the library code.
FUZZ_CFLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS -fsanitize=fuzzer-no-link"
cmake -S "$SRC" -B "$FUZZ_BUILD" \
	-DCMAKE_BUILD_TYPE=Debug \
	-DCMAKE_C_FLAGS="$FUZZ_CFLAGS" \
	-DCMAKE_C_FLAGS_DEBUG="-O1" \
	-DPLIBSYS_TESTS=OFF -DPLIBSYS_BUILD_DOC=OFF -DPLIBSYS_BUILD_STATIC=ON
cmake --build "$FUZZ_BUILD" -j"$MAYHEM_JOBS" --target plibsysstatic
LIB="$FUZZ_BUILD/src/libplibsysstatic.a"
INC=(-I"$SRC/src" -I"$FUZZ_BUILD/src")
LIBS=(-lpthread -ldl -lm -lrt)

# 2) Each harness twice: libFuzzer binary + run-once standalone reproducer.
mkdir -p "$OBJ"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$SRC/mayhem/lsan_off.c" -o "$OBJ/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$OBJ/standalone_main.o"
for t in $TARGETS; do
	$CC $SANITIZER_FLAGS $DEBUG_FLAGS -O1 -fsanitize=fuzzer-no-link "${INC[@]}" \
		-c "$SRC/mayhem/harnesses/$t.c" -o "$OBJ/$t.o"
	$CC $SANITIZER_FLAGS $DEBUG_FLAGS $LIB_FUZZING_ENGINE "$OBJ/$t.o" "$OBJ/lsan_off.o" \
		"$LIB" "${LIBS[@]}" -o "$SRC/$t"
	$CC $SANITIZER_FLAGS $DEBUG_FLAGS "$OBJ/standalone_main.o" "$OBJ/$t.o" "$OBJ/lsan_off.o" \
		"$LIB" "${LIBS[@]}" -o "$SRC/$t-standalone"
done

# 3) Upstream's own unit tests, with the project's NORMAL flags (independent build).
cmake -S "$SRC" -B "$TEST_BUILD" \
	-DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
	-DPLIBSYS_TESTS=ON -DPLIBSYS_BUILD_DOC=OFF
cmake --build "$TEST_BUILD" -j"$MAYHEM_JOBS"
