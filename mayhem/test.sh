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

# Upstream's GLib unit tests (src/tests, built by build.sh into build-tests/). Each runs in TAP mode;
# every "ok"/"not ok" line is one assertion-backed test case. A binary that emits no TAP plan
# (missing, or neutered into a no-op) counts as a failure.
TESTS="test_array test_query test_size_utils test_string_utils test_time_utils test_database_entry
       test_database_include test_database_exclude test_database_chunked_array test_database_index_store
       test_database test_database_file"
passed=0; failed=0; skipped=0
export G_TEST_SRCDIR="$SRC/src/tests" G_TEST_BUILDDIR="$SRC/build-tests/src/tests"
for t in $TESTS; do
  bin="$SRC/build-tests/src/tests/$t"
  if [ ! -x "$bin" ]; then
    echo "MISSING $bin (build.sh should have built it)" >&2
    failed=$((failed + 1)); continue
  fi
  out=$(cd "$SRC/build-tests/src/tests" && timeout 300 "$bin" --tap 2>&1); rc=$?
  p=$(grep -E "^ok [0-9]+" <<<"$out" | grep -vc "# SKIP")
  s=$(grep -E '^ok [0-9]+' <<<"$out" | grep -c '# SKIP')
  f=$(grep -cE '^not ok [0-9]+' <<<"$out")
  if ! grep -qE '^1\.\.[0-9]+' <<<"$out" || [ $((p + s + f)) -eq 0 ]; then
    echo "$t: no TAP results (rc=$rc)" >&2; echo "$out" | tail -20 >&2
    f=$((f + 1))
  elif [ "$rc" -ne 0 ] && [ "$f" -eq 0 ]; then
    echo "$t: exited $rc" >&2; echo "$out" | tail -20 >&2
    f=1
  fi
  echo "$t: passed=$p failed=$f skipped=$s"
  passed=$((passed + p)); failed=$((failed + f)); skipped=$((skipped + s))
done

emit_ctrf "glib-test" "$passed" "$failed" "$skipped"
