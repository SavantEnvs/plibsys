#!/usr/bin/env bash
#
# mayhem/test.sh — RUN plibsys's own unit tests (built by mayhem/build.sh with normal flags into
# mayhem/build-tests/tests). Each upstream test binary checks known values with P_TEST_CHECK and
# prints "Test passed" only when every check held, so a test counts as passed only when it exits 0
# AND its last output line is exactly "Test passed" (a neutered/no-op binary prints nothing).
# Emits a CTRF report; exit non-zero iff any test failed.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"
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

TESTDIR="$SRC/mayhem/build-tests/tests"
LIBSO="$SRC/mayhem/build-tests/src/libplibsys.so"
# Every test upstream's tests/CMakeLists.txt registers (all 28).
TESTS="patomic_test pcondvariable_test pcryptohash_test perror_test pdir_test pfile_test
phashtable_test pinifile_test plibraryloader_test plist_test pmacros_test pmain_test pmem_test
pmutex_test pprocess_test prwlock_test psemaphore_test pshm_test pshmbuffer_test psocket_test
psocketaddress_test pspinlock_test pstdarg_test pstring_test ptimeprofiler_test ptree_test ptypes_test puthread_test"
SKIPPED=0

if [ ! -d "$TESTDIR" ]; then
  echo "test.sh: $TESTDIR missing — mayhem/build.sh did not build the unit tests" >&2
  emit_ctrf "plibsys-unit" 0 1 "$SKIPPED"
  exit 1
fi

passed=0 failed=0
work="$(mktemp -d)"
for t in $TESTS; do
  args=()
  [ "$t" = plibraryloader_test ] && args=(-- "$LIBSO")
  out="$work/$t.out"
  # Run from a scratch dir: some tests create files/dirs in the cwd.
  ( cd "$work" && "$TESTDIR/$t" "${args[@]}" ) >"$out" 2>&1
  rc=$?
  if [ "$rc" -eq 0 ] && [ "$(tail -n 1 "$out")" = "Test passed" ]; then
    passed=$((passed + 1)); echo "PASS $t"
  else
    failed=$((failed + 1)); echo "FAIL $t (rc=$rc)"; tail -n 20 "$out"
  fi
done
rm -rf "$work"

emit_ctrf "plibsys-unit" "$passed" "$failed" "$SKIPPED"
