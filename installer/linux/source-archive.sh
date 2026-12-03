#!/usr/bin/env bash
# The full source of a release (D410): CoolSynth with its submodules (JUCE, clap-juce-extensions and theirs, the
# engine), which GitHub's own "Source code" downloads leave out, so those cannot be built.
#   installer/linux/source-archive.sh <output folder> <name>
# Writes CoolSynth-source-<name>.tar.gz, unpacking to CoolSynth-<name>/, from the commit checked out (HEAD) and the
# submodule commits it records. Needs the submodules checked out.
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
git archive --format=tar --prefix="$prefix/" -o "$tarball" HEAD
# Each submodule at the commit its parent records, appended under its own path. Own names for the two: foreach's
# script uses `prefix` itself and would overwrite it.
export COOLSYNTH_TAR="$tarball" COOLSYNTH_PREFIX="$prefix"
git submodule foreach --quiet --recursive \
    'git archive --format=tar --prefix="$COOLSYNTH_PREFIX/$displaypath/" -o "$COOLSYNTH_TAR.part" HEAD && tar -Af "$COOLSYNTH_TAR" "$COOLSYNTH_TAR.part" && rm "$COOLSYNTH_TAR.part"'
gzip -9n < "$tarball" > "$output/CoolSynth-source-$name.tar.gz"
(cd "$output" && sha256sum "CoolSynth-source-$name.tar.gz")
