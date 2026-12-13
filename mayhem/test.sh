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

# Upstream's own test programs, built by build.sh with the project's normal flags:
#   map-test           spine-cpp's container/allocation unit test (prints "MapTest passed")
#   headless-test      spine-cpp/tests/HeadlessTest.cpp: loads a skeleton + atlas, poses/animates it and
#                      serializes SkeletonData, the Skeleton and the AnimationState as JSON
#   c headless-test    spine-c/tests/headless-test.c: the same through the spine-c API
# Each output is compared with a known-good golden (sha256 of the multi-MB serializations, or the
# whole text), produced from these examples at the integrated upstream commit — the same check as
# upstream's spine-cpp/tests/test.sh, over the whole output instead of its first 10 lines.
CPP=build/mayhem-test-cpp
SC=build/mayhem-test-c
E=examples
for b in "$CPP/map-test" "$CPP/headless-test" "$SC/headless-test"; do
  [ -x "$b" ] || { echo "missing $b: build.sh must build it" >&2; emit_ctrf "spine-headless" 0 1; exit 1; }
done
export LC_ALL=C
passed=0; failed=0
check() { # check <name> <expected sha256> <command...>
  local name="$1" want="$2"; shift 2
  local got
  got=$("$@" 2>/dev/null | sha256sum | cut -d' ' -f1)
  if [ "$got" = "$want" ]; then echo "PASS $name"; passed=$((passed+1));
  else echo "FAIL $name (sha256 $got, expected $want)"; failed=$((failed+1)); fi
}
check_text() { # check_text <name> <golden file> <command...>
  local name="$1" golden="$2"; shift 2
  if diff -u "$golden" <("$@" 2>&1); then echo "PASS $name"; passed=$((passed+1));
  else echo "FAIL $name"; failed=$((failed+1)); fi
}
G=mayhem/test-golden
check_text map-test "$G/map-test.txt" "$CPP/map-test"
check cpp-spineboy-skel-data   55efcdcae48a7d0e3e4f95048cc030dcfcbc8e23f8171deef8c5a1e06850dcf2 "$CPP/headless-test" $E/spineboy/export/spineboy-pro.skel $E/spineboy/export/spineboy-pma.atlas
check cpp-spineboy-json-data   f7d16b1de757b6e8ce7e561606b1276ce4e64192158b5f93a88e03554a4a83ff "$CPP/headless-test" $E/spineboy/export/spineboy-pro.json $E/spineboy/export/spineboy-pma.atlas
check cpp-coin-json-data       6230c4a7067b12920c48802cf8dc0cb5e948457b4976bc351bea4b6a80c48312 "$CPP/headless-test" $E/coin/export/coin-pro.json $E/coin/export/coin-pma.atlas
check cpp-coin-skel-animation  3c84e7827e3782ccb0152ff6a2c42806a4c26e50b7aa2ee65f8d306954e4cd34 "$CPP/headless-test" $E/coin/export/coin-pro.skel $E/coin/export/coin-pma.atlas animation
check cpp-spineboy-idle-to-run 92de63835143bb26e4e2d6fa818e431461a2b3c5ee6ea74ab80db29df95d8440 "$CPP/headless-test" $E/spineboy/export/spineboy-pro.skel $E/spineboy/export/spineboy-pma.atlas idle run
check cpp-raptor-json-walk     3622613f4f270b3bf6880e937c26f8fc9ca8dddcc73550a8e8e71939e8338bd4 "$CPP/headless-test" $E/raptor/export/raptor-pro.json $E/raptor/export/raptor-pma.atlas walk
check_text c-spineboy-json-walk "$G/c-spineboy-json-walk.txt" "$SC/headless-test" $E/spineboy/export/spineboy-pro.json $E/spineboy/export/spineboy-pma.atlas walk
check_text c-spineboy-skel-run  "$G/c-spineboy-skel-run.txt"  "$SC/headless-test" $E/spineboy/export/spineboy-pro.skel $E/spineboy/export/spineboy-pma.atlas run
emit_ctrf "spine-headless" "$passed" "$failed"
