#!/usr/bin/env bash
# The Linux crash hunt (validators-debug.yml): pluginval on the VST3, again and again, each run under gdb (mode gdb)
# or bare (plain, or asan with the sanitizer's runtime preloaded), in one Xvfb screen. Every run's log is kept; the
# summary counts the runs that ended by a signal and prints the stacks gdb took.
#   scripts/ci/ValidatorsDebug.sh <mode> <runs> <strictness> <vst3> <pluginval> <out>
set -uo pipefail

mode="$1"; runs="$2"; strictness="$3"; vst3="$4"; pluginval="$5"; out="$6"
mkdir -p "$out"
empty="$out/empty-library"
mkdir -p "$empty"
export COOLSYNTH_TEST_HOST=1 COOLSYNTH_LIBRARY="$empty"
root="$(cd "$(dirname "$0")/../.." && pwd)"

preload=""
# clang 23 keeps its runtimes per target (libclang_rt.asan.so); older ones named the architecture
runtime() {
    local dir; dir="$(clang++ -print-runtime-dir)"
    if [[ -f "$dir/libclang_rt.$1.so" ]]; then echo "$dir/libclang_rt.$1.so"
    else clang++ -print-file-name="libclang_rt.$1-x86_64.so"; fi
}
if [[ "$mode" == "asan" ]]; then
    preload="$(runtime asan)"
    export ASAN_OPTIONS="detect_leaks=0:abort_on_error=0:halt_on_error=1:print_stacktrace=1:fast_unwind_on_malloc=0"
    echo "ASan runtime: $preload"
fi
if [[ "$mode" == "trace" ]]; then
    # bare, with a SIGSEGV handler preloaded that writes where it hit (SegvTrace.c)
    clang -shared -fPIC -O1 -g -o "$out/SegvTrace.so" "$root/scripts/ci/SegvTrace.c" || exit 1
    preload="$out/SegvTrace.so"
fi
if [[ "$mode" == "tsan" ]]; then
    preload="$(runtime tsan)"
    export TSAN_OPTIONS="halt_on_error=0:report_signal_unsafe=0:second_deadlock_stack=1"
    echo "TSan runtime: $preload"
fi

crashed=0
for i in $(seq 1 "$runs"); do
    log="$out/run-$i.log"
    args=(--validate-in-process --strictness-level "$strictness" --timeout-ms 120000
          --output-dir "$out/pluginval-$i" "$vst3")
    mkdir -p "$out/pluginval-$i"
    started=$(date +%s)
    if [[ "$mode" == "gdb" ]]; then
        gdb -q -batch -x "$root/scripts/ci/pluginval.gdb" --args "$pluginval" "${args[@]}" > "$log" 2>&1
        code=$?
    elif [[ -n "$preload" ]]; then
        LD_PRELOAD="$preload" "$pluginval" "${args[@]}" > "$log" 2>&1
        code=$?
    else
        "$pluginval" "${args[@]}" > "$log" 2>&1
        code=$?
    fi
    seconds=$(( $(date +%s) - started ))
    signal=$(grep -m1 -oE "received signal SIG[A-Z]+|Program terminated with signal SIG[A-Z]+" "$log" || true)
    sanitizer=$(grep -m1 -oE "ERROR: AddressSanitizer: [a-z-]+|WARNING: ThreadSanitizer: [a-z -]+" "$log" || true)
    result=$(grep -m1 -oE "^(SUCCESS|FAILURE)$" "$log" || true)
    if [[ -n "$signal" || $code -gt 128 || -n "$sanitizer" ]]; then
        crashed=$((crashed + 1))
    fi
    echo "run $i: exit $code, ${seconds} s, pluginval ${result:-no verdict}${signal:+, $signal}${sanitizer:+, $sanitizer}"
done

echo
echo "$crashed of $runs runs ended by a signal or a sanitizer report"
for log in "$out"/run-*.log; do
    if grep -qE "received signal SIG|ERROR: AddressSanitizer|WARNING: ThreadSanitizer|=== SegvTrace" "$log"; then
        echo
        echo "::group::$(basename "$log")"
        # gdb's stacks, the sanitizer's report, SegvTrace's, and the last lines pluginval wrote before them
        grep -n -E "Starting tests in|received signal|=== " "$log" | tail -n 12
        awk '/received signal|=== pluginval stopped|ERROR: AddressSanitizer|WARNING: ThreadSanitizer|=== SegvTrace:/{p=1} p' "$log" | head -n 400
        echo "::endgroup::"
    fi
done
# The threads alive at the last dlclose and at exit in the first run, crashed or not: who outlives the plugin.
first="$out/run-1.log"
if [[ -f "$first" ]] && grep -q "=== dlclose" "$first"; then
    echo
    echo "::group::run-1: the threads at dlclose and at exit"
    awk '/=== (dlclose|exit): the threads alive/{p=1} /Starting tests in/{p=0} p' "$first" | head -n 300
    echo "::endgroup::"
fi
[[ $crashed -eq 0 ]]
