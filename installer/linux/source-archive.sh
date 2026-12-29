#!/usr/bin/env bash
# The full source of a release (D410): CoolSynth with its submodules (clap-juce-extensions and theirs, the engine),
# which GitHub's own "Source code" downloads leave out. JUCE stays out (the owner, 2026-12-29: JUCE's licence is
# JUCE's to give): JUCE-VERSION.txt at the top names the JUCE to fetch into external/JUCE, and CMakeLists.txt stops
# with that line when it is missing.
#   installer/linux/source-archive.sh <output folder> <name>
# Writes CoolSynth-source-<name>.tar.gz, unpacking to CoolSynth-<name>/, from the commit checked out (HEAD) and the
# submodule commits it records. Needs the submodules checked out (JUCE for its version tag).
set -euo pipefail

if [[ $# -ne 2 ]]; then
    echo "usage: $0 <output folder> <name>" >&2
    exit 2
fi
mkdir -p "$1"
output="$(cd "$1" && pwd)"
name="$2"
root="$(cd "$(dirname "$0")/../.." && pwd)"
prefix="CoolSynth-$name"

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
tarball="$work/source.tar"

cd "$root"
# The JUCE the build uses: the commit this commit records for external/JUCE, and its release tag.
jucecommit="$(git rev-parse HEAD:external/JUCE)"
if [[ "$(git -C external/JUCE rev-parse HEAD)" != "$jucecommit" ]]; then
    echo "external/JUCE is not checked out at the commit HEAD records ($jucecommit)" >&2
    exit 1
fi
jucetag="$(git -C external/JUCE describe --tags --exact-match HEAD)"

git archive --format=tar --prefix="$prefix/" -o "$tarball" HEAD
# Each submodule at the commit its parent records, appended under its own path, but no JUCE: neither external/JUCE
# nor the engine's own copy for building it alone. Own names for the two: foreach's script uses `prefix` itself and
# would overwrite it.
export COOLSYNTH_TAR="$tarball" COOLSYNTH_PREFIX="$prefix"
git submodule foreach --quiet --recursive \
    'case "$displaypath" in external/JUCE|*/external/JUCE) exit 0 ;; esac
     git archive --format=tar --prefix="$COOLSYNTH_PREFIX/$displaypath/" -o "$COOLSYNTH_TAR.part" HEAD && tar -Af "$COOLSYNTH_TAR" "$COOLSYNTH_TAR.part" && rm "$COOLSYNTH_TAR.part"'

mkdir -p "$work/top/$prefix"
printf '%s\n' \
    "CoolSynth $name's source, without JUCE." \
    "" \
    "CoolSynth is built with JUCE, which this archive leaves out: JUCE has its own licence. Whoever builds CoolSynth" \
    "uses JUCE under JUCE's terms, their own: the JUCE 9 licence's free Starter tier within its conditions, a paid" \
    "tier, or the AGPLv3 (https://juce.com/legal/juce-9-licence/). CoolSynth's own code is MIT (LICENSE)." \
    "" \
    "JUCE version: $jucetag" \
    "JUCE commit: $jucecommit" \
    "Fetch: git clone --depth 1 --branch $jucetag https://github.com/juce-framework/JUCE.git external/JUCE" \
    "" \
    "Run the Fetch line in the folder this file is in, then build as CONTRIBUTING.md says: CMakeLists.txt reads JUCE" \
    "from external/JUCE. 'git -C external/JUCE rev-parse HEAD' prints the commit above." \
    > "$work/top/$prefix/JUCE-VERSION.txt"
tar -rf "$tarball" -C "$work/top" --owner=0 --group=0 "$prefix/JUCE-VERSION.txt"

if tar -tf "$tarball" | grep -q -E "^$prefix/(.*/)?external/JUCE/."; then
    echo "JUCE's source got into the archive" >&2
    exit 1
fi
gzip -9n < "$tarball" > "$output/CoolSynth-source-$name.tar.gz"
(cd "$output" && sha256sum "CoolSynth-source-$name.tar.gz")
