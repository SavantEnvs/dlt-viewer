#!/usr/bin/env bash
#
# mayhem/build.sh — dlt-viewer: sanitized libFuzzer harnesses over libqdlt, plus upstream's own
# gtest suite (qdlt/tests) built with the project's normal flags for mayhem/test.sh.
# Runs inside the commit image as `mayhem` in /mayhem; re-runnable and offline (Qt, GTest, CMake
# and Ninja come from apt in mayhem/Dockerfile; nothing is fetched here).
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE STANDALONE_FUZZ_MAIN MAYHEM_JOBS COVERAGE_FLAGS

cd "$SRC"

# 1+2) libqdlt compiled statically with the sanitizers, and every harness linked twice: the
#      libFuzzer binary and the run-once -standalone reproducer (mayhem/fuzz/CMakeLists.txt).
#      mayhem/lsan_off.cc (LeakSanitizer off, ASan/UBSan untouched) is linked into every binary.
#      build/ is gitignored upstream, so `git clean -ffdX` removes these build trees.
#      -fsanitize=fuzzer-no-link puts libFuzzer's coverage instrumentation on libqdlt itself (the
#      harness link adds the engine), so the fuzzer is guided by the parser's edges, not the harness'.
COV_FLAGS=""
# libqdlt reads multi-byte header fields through casted byte pointers (e.g. qdltmsg.cpp
# `*((quint16*)...)`) on every message; UBSan's alignment check would abort on nearly every input
# for a pattern that is benign on the x86-64 targets. Only that one check is relaxed; ASan and the
# rest of UBSan stay on and halting. `enum` is relaxed for the same reason: header bit-fields
# (message type, filter type) are stored straight into enum-typed members (qdltmsg.cpp:667), so
# any byte value outside the enumerators aborts before the parser does any real work.
UBSAN_RELAX=""
case "$SANITIZER_FLAGS" in *undefined*) UBSAN_RELAX="-fno-sanitize=alignment,enum" ;; esac
case "$LIB_FUZZING_ENGINE" in *-fsanitize=fuzzer*) COV_FLAGS="-fsanitize=fuzzer-no-link" ;; esac
cmake -S mayhem/fuzz -B build/mayhem-fuzz -G Ninja \
    -DCMAKE_BUILD_TYPE=None \
    -DLSAN_OFF_SRC="$SRC/mayhem/lsan_off.cc" \
    -DCMAKE_C_FLAGS="-O1 $SANITIZER_FLAGS $UBSAN_RELAX $COV_FLAGS $DEBUG_FLAGS" \
    -DCMAKE_CXX_FLAGS="-O1 $SANITIZER_FLAGS $UBSAN_RELAX $COV_FLAGS $DEBUG_FLAGS"
cmake --build build/mayhem-fuzz -j"$MAYHEM_JOBS"
for f in fuzz_msg fuzz_file fuzz_connection fuzz_pcap fuzz_mf4 fuzz_ctrlmsg fuzz_filter fuzz_dbus fuzz_nonverbose fuzz_filetransfer; do
    install -m 0755 "build/mayhem-fuzz/$f" "/mayhem/$f"
    install -m 0755 "build/mayhem-fuzz/$f-standalone" "/mayhem/$f-standalone"
done

# 3) Upstream's own unit tests (qdlt/tests, enabled when GTest is found), with NORMAL flags.
env -u CFLAGS -u CXXFLAGS -u LDFLAGS \
cmake -S . -B build/mayhem-tests -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS" -DCMAKE_SHARED_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build build/mayhem-tests -j"$MAYHEM_JOBS" --target test_qdlt test_dltoptmanager test_dltv2fileraw
