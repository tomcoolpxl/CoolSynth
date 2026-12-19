#!/usr/bin/env bash
# The macOS build (D234), as CI runs it and as it runs on a Mac: configure, build, test, then package. Apple Silicon,
# macOS 13 or newer, signed ad hoc (not notarised).
#   scripts/ci/BuildAndTestMac.sh <Debug|Release> [--no-tests] [--package <name>] [--auval]
# Output in build/ci: logs/, Testing/ctest-results.xml, and with --package, packages/ holding the installer
# CoolSynth-Setup-<name>.pkg, CoolSynth-macos-arm64-{standalone,vst3,clap,au}-<name>.zip and their SHA-256 sums
# (installer/macos/package.py). With --auval, Apple's auval checks the Audio Unit last (logs/auval.log); a failure
# fails the script, and at a tag the release (D624).
set -euo pipefail

configuration="${1:-}"
if [[ "$configuration" != "Debug" && "$configuration" != "Release" ]]; then
    echo "usage: $0 <Debug|Release> [--no-tests] [--package <name>] [--auval]" >&2
    exit 2
fi
shift

runTests=1
packageName=""
runAuval=0
while [[ $# -gt 0 ]]; do
    case "$1" in
        --no-tests) runTests=0; shift ;;
        --package) packageName="${2:?--package needs a name}"; shift 2 ;;
        --auval) runAuval=1; shift ;;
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
xcrun --show-sdk-version | sed 's/^/macOS SDK: /'

cmake --preset macos-ci 2>&1 | tee "$logs/configure.log"
# Without tests (the release, D584) only what installer/macos/package.py ships: the app, the VST3, the CLAP and the
# Audio Unit. (The +"..." form keeps an empty list safe under set -u in the Mac's Bash 3.2.)
targets=()
if [[ $runTests -eq 0 ]]; then
    targets=(--target CoolSynth_Standalone CoolSynth_VST3 CoolSynth_CLAP CoolSynth_AU)
fi
cmake --build "$build" --config "$configuration" ${targets[@]+"${targets[@]}"} 2>&1 | tee "$logs/build.log"

if [[ $runTests -eq 1 ]]; then
    mkdir -p "$build/Testing"
    ctest --test-dir "$build" -C "$configuration" --output-on-failure --timeout 3600 \
        --output-junit "$build/Testing/ctest-results.xml" 2>&1 | tee "$logs/ctest.log"
fi

if [[ -n "$packageName" ]]; then
    packages="$build/packages"
    rm -rf "$packages"
    mkdir -p "$packages"
    python3 "$root/installer/macos/package.py" "$build/CoolSynth_artefacts/$configuration" "$packages" "$packageName" \
        2>&1 | tee "$logs/package.log"
    cat "$packages/CoolSynth-macos-arm64-sha256-$packageName.txt"
fi

if [[ $runAuval -eq 1 ]]; then
    # The Audio Unit as it ships (the signed bundle from its zip, or the built one without --package), in the user's
    # Components folder where the installer puts it. The registrar is restarted so it sees the new bundle; it may not
    # be running, so its killall must not fail the script. Apple warns against this in an installer, not on a runner.
    components="$HOME/Library/Audio/Plug-Ins/Components"
    mkdir -p "$components"
    rm -rf "$components/CoolSynth.component"
    if [[ -n "$packageName" ]]; then
        ditto -x -k "$build/packages/CoolSynth-macos-arm64-au-$packageName.zip" "$components"
    else
        ditto "$build/CoolSynth_artefacts/$configuration/AU/CoolSynth.component" "$components/CoolSynth.component"
    fi
    rm -rf "$HOME/Library/Caches/AudioUnitCache"
    killall -9 AudioComponentRegistrar 2>/dev/null || true
    # As every validator (GEMINI.md): COOLSYNTH_TEST_HOST and an empty library, so the plugin leaves the MiniLab,
    # the flight log and the library alone. aumu = instrument, Csyn = PLUGIN_CODE, Tcpx = PLUGIN_MANUFACTURER_CODE.
    emptyLibrary="$build/auval-empty-library"
    rm -rf "$emptyLibrary"
    mkdir -p "$emptyLibrary"
    auval -a 2>&1 | grep -i coolsynth || echo "auval -a does not list CoolSynth (yet)"
    COOLSYNTH_TEST_HOST=1 COOLSYNTH_LIBRARY="$emptyLibrary" auval -v aumu Csyn Tcpx 2>&1 | tee "$logs/auval.log"
fi
