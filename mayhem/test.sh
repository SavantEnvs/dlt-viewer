#!/usr/bin/env bash
#
# mayhem/test.sh — RUN this repo's OWN functional test suite (already built by mayhem/build.sh).
# exit 0 = pass. EDIT per repo. PATCH-grade oracle: after an agent patches the source, the grader
# rebuilds (build.sh) then runs this. DELETE this file if the repo has no meaningful tests.
#
# IMPORTANT:
#  * Must assert BEHAVIOR/OUTPUT, not just exit status. The oracle has to check asserted values /
#    golden-output diffs / known-answer results — so a PATCH that "fixes" a bug by making the program
#    exit(0) (or any no-op) FAILS here. Running inputs and checking only "exit 0 / didn't crash" is
#    NOT a functional test (it's trivially reward-hackable) — use the project's real assertion suite.
#  * Do NOT build here — mayhem/build.sh already compiled the test suite (with the project's normal
#    flags). This script only RUNS the pre-built tests and reports counts. If the test runner is
#    missing, that's a build.sh bug — fail loudly rather than silently rebuilding.
#  * REQUIRED OUTPUT — a CTRF (https://ctrf.io) summary so Mayhem/the PATCH grader reads the counts:
#      - writes a CTRF JSON report to ${CTRF_REPORT:-$SRC/ctrf-report.json}, and
#      - prints a one-line `CTRF {...}` marker to stdout (same JSON, compact).
#    Only `results.summary` (with tests/passed/failed/pending/skipped/other) is required.
#    Use the emit_ctrf helper below; it computes tests = passed+failed+skipped and sets the exit
#    code (0 iff failed==0). Map your framework's output to passed/failed/skipped.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${MAYHEM_JOBS:=$(nproc)}"   # build parallelism; env-overridable, falls back to nproc (use -j"$MAYHEM_JOBS")
cd "$SRC"

# emit_ctrf <tool> <passed> <failed> [skipped] [pending] [other]
# Writes a CTRF report (file + stdout `CTRF {...}` marker) and returns non-zero iff failed>0.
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

# Upstream's gtest binaries (built by mayhem/build.sh). Each test case asserts decoded values
# (control-message fields, argument decoding, file indexing, DLTv2 parsing), so a neutered
# library or runner yields fewer/failed tests.
T="$SRC/build/mayhem-tests/qdlt/tests"
passed=0; failed=0; skipped=0
run_gtest() {  # run_gtest <binary> <workdir> <expected test count>
  local bin="$1" wd="$2" expect="$3" log p f s ran
  if [ ! -x "$bin" ]; then echo "missing test runner $bin (build.sh bug)" >&2; failed=$((failed + expect)); return; fi
  log=$(cd "$wd" && QT_QPA_PLATFORM=offscreen "$bin" 2>&1); echo "$log"
  ran=$(echo "$log" | sed -n 's/^\[==========\] \([0-9]*\) tests\? from .* ran\..*/\1/p' | tail -1)
  p=$(echo "$log" | sed -n 's/^\[  PASSED  \] \([0-9]*\) tests\?\..*/\1/p' | tail -1)
  f=$(echo "$log" | grep -c '^\[  FAILED  \] [A-Za-z]')
  s=$(echo "$log" | sed -n 's/^\[  SKIPPED \] \([0-9]*\) tests\?,.*/\1/p' | tail -1)
  p=${p:-0}; s=${s:-0}; ran=${ran:-0}
  # A runner that reported no results (died, or was neutered) counts as one failure.
  [ $((p + f + s)) -gt 0 ] || f=1
  [ "$ran" -ge "$expect" ] || echo "note: $bin ran $ran tests, fewer than the $expect expected" >&2
  passed=$((passed + p)); failed=$((failed + f)); skipped=$((skipped + s))
}
run_gtest "$T/test_qdlt" "$T" 20
run_gtest "$T/test_dltoptmanager" "$T" 12
run_gtest "$T/test_dltv2fileraw" "$SRC/qdlt/tests" 1
emit_ctrf "gtest" "$passed" "$failed" "$skipped"
