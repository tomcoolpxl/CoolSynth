#!/usr/bin/env bash
# The Linux build (D408, D410), as CI runs it and as it runs on a Linux computer: configure, build, test, then
# package. x86_64, Clang; CI builds in an Ubuntu 22.04 container so the builds run on glibc 2.35 and newer.
#   scripts/ci/BuildAndTestLinux.sh <Debug|Release> [--no-tests] [--package <name>]
# Output in build/ci: logs/, Testing/ctest-results.xml, and with --package, packages/ (installer/linux/package.sh,
# and the full source archive, installer/linux/source-archive.sh).
set -euo pipefail

configuration="${1:-}"
if [[ "$configuration" != "Debug" && "$configuration" != "Release" ]]; then
    echo "usage: $0 <Debug|Release> [--no-tests] [--package <name>]" >&2
    exit 2
fi
shift

runTests=1
packageName=""
while [[ $# -gt 0 ]]; do
    case "$1" in
        --no-tests) runTests=0; shift ;;
        --package) packageName="${2:?--package needs a name}"; shift 2 ;;
        *) echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

root="$(cd "$(dirname "$0")/../.." && pwd)"
build="$root/build/ci"
logs="$build/logs"
mkdir -p "$logs"
cd "$root"

echo "Configuration: $configuration"
echo "Runner image: ${ImageOS:-local} ${ImageVersion:-}"
grep PRETTY_NAME /etc/os-release || true
ldd --version | sed -n 1p
clang++ --version | sed -n 1p

cmake --preset linux-ci 2>&1 | tee "$logs/configure.log"
# Without tests (the release, D584) only what installer/linux/package.sh ships: the app, the VST3 and the CLAP.
targets=()
if [[ $runTests -eq 0 ]]; then
    targets=(--target CoolSynth_Standalone CoolSynth_VST3 CoolSynth_CLAP)
fi
cmake --build "$build" --config "$configuration" ${targets[@]+"${targets[@]}"} 2>&1 | tee "$logs/build.log"

if [[ $runTests -eq 1 ]]; then
    mkdir -p "$build/Testing"
    # The panel snapshots and editor tests open windows: a screen of their own where there is none (CI).
    run=()
    if [[ -z "${DISPLAY:-}" && -z "${WAYLAND_DISPLAY:-}" ]]; then
        run=(xvfb-run --auto-servernum --server-args="-screen 0 1920x1080x24")
    fi
    "${run[@]}" ctest --test-dir "$build" -C "$configuration" --output-on-failure --timeout 3600 \
        --output-junit "$build/Testing/ctest-results.xml" 2>&1 | tee "$logs/ctest.log"
fi

if [[ -n "$packageName" ]]; then
    packages="$build/packages"
    rm -rf "$packages"
    mkdir -p "$packages"
    "$root/installer/linux/package.sh" "$build/CoolSynth_artefacts/$configuration" "$packages" "$packageName" \
        2>&1 | tee "$logs/package.log"
    "$root/installer/linux/source-archive.sh" "$packages" "$packageName" 2>&1 | tee -a "$logs/package.log"
    (cd "$packages" && sha256sum "CoolSynth-source-$packageName.tar.gz" >> "CoolSynth-linux-x64-sha256-$packageName.txt")
fi
