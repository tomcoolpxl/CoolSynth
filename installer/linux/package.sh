#!/usr/bin/env bash
# Packages a Linux build of CoolSynth (D410).
#   installer/linux/package.sh <artefacts folder> <output folder> <name>
#   e.g. installer/linux/package.sh build/ci/CoolSynth_artefacts/Release build/ci/packages v0.9.0
# Writes into the output folder:
#   CoolSynth-linux-x64-<name>.tar.gz   the app, VST3, CLAP and install.sh in a folder CoolSynth-<name>
#   CoolSynth-linux-x64-<name>.deb/.rpm for every user of the computer (nfpm, when it is on PATH)
#   install-linux.sh                    the one-line installer, fixed to this release
#   PKGBUILD                            the AUR's coolsynth-bin for this release
#   CoolSynth-linux-x64-sha256-<name>.txt the checksums of the archive and the packages
set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "usage: $0 <artefacts folder> <output folder> <name>" >&2
    exit 2
fi
artefacts="$(cd "$1" && pwd)"
mkdir -p "$2"
output="$(cd "$2" && pwd)"
name="$3"
here="$(cd "$(dirname "$0")" && pwd)"
root="$(cd "$here/../.." && pwd)"

# The packages' version: the tag without its v (deb and rpm need a digit first); a run without a tag falls back on
# the project's version with the run's name after it.
if [[ "$name" =~ ^v[0-9] ]]; then
    version="${name#v}"
else
    version="$(sed -n 's/^project(CoolSynth VERSION \([0-9.]*\).*/\1/p' "$root/CMakeLists.txt")+${name//[^A-Za-z0-9.]/.}"
fi

work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
stage="$work/CoolSynth-$name"
mkdir -p "$stage"
cp "$artefacts/Standalone/CoolSynth" "$stage/CoolSynth"
cp -R "$artefacts/VST3/CoolSynth.vst3" "$stage/"
cp "$artefacts/CLAP/CoolSynth.clap" "$stage/"
cp "$here/install.sh" "$here/coolsynth.desktop" "$stage/"
cp "$root/resources/icon/coolsynth-icon-512.png" "$stage/coolsynth.png"
cp "$root/LICENSE" "$root/THIRD_PARTY_NOTICES.txt" "$stage/"
# The instruments' downloader (D565), with the families of installer/Instruments.iss written into it.
python3 -I "$here/instruments_list.py" > "$work/instruments.list"
sed -e "/^# @INSTRUMENTS@\$/{r $work/instruments.list" -e 'd}' "$here/coolsynth-instruments" > "$stage/coolsynth-instruments"
grep -q "^    'keys|" "$stage/coolsynth-instruments" || { echo "coolsynth-instruments got no instrument list" >&2; exit 1; }
chmod 755 "$stage/CoolSynth" "$stage/CoolSynth.clap" "$stage/install.sh" "$stage/coolsynth-instruments"
strip --strip-unneeded "$stage/CoolSynth" "$stage/CoolSynth.clap" "$stage"/CoolSynth.vst3/Contents/x86_64-linux/*.so

archive="CoolSynth-linux-x64-$name.tar.gz"
tar -C "$work" --owner=0 --group=0 -czf "$output/$archive" "CoolSynth-$name"
packages=("$archive")

if command -v nfpm > /dev/null; then
    for format in deb rpm; do
        (cd "$stage" && COOLSYNTH_VERSION="$version" nfpm package --config "$here/nfpm.yaml" --packager "$format" \
            --target "$output/CoolSynth-linux-x64-$name.$format")
        packages+=("CoolSynth-linux-x64-$name.$format")
    done
else
    echo "nfpm not found: no .deb or .rpm (CI installs it)." >&2
fi

sums="CoolSynth-linux-x64-sha256-$name.txt"
(cd "$output" && sha256sum "${packages[@]}" > "$sums")
digest="$(cut -d ' ' -f 1 < <(grep " $archive\$" "$output/$sums"))"

sed "s/@TAG@/$name/g" "$here/get.sh" > "$output/install-linux.sh"
# pacman's version: no hyphen, and a pre-release written straight after the digits, 1.0.0-rc.1 as 1.0.0rc1, so it sorts
# below 1.0.0 (vercmp: 1.0rc < 1.0 < 1.0.a). nfpm makes the .deb's and the .rpm's 1.0.0~rc.1 itself.
pkgver="$version"
if [[ "$version" == *-* ]]; then
    pre="${version#*-}"
    pkgver="${version%%-*}${pre//[.-]/}"
fi
sed -e "s/@TAG@/$name/g" -e "s/@PKGVER@/$pkgver/" -e "s/@SHA256@/$digest/" "$here/PKGBUILD.in" \
    > "$output/PKGBUILD"

cat "$output/$sums"
