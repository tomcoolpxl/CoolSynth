#!/bin/sh
# CoolSynth's one-line installer for Linux (D410), published on each release as install-linux.sh:
#   curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-linux.sh | sh
# or, to read it first:
#   curl -fsSLO https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-linux.sh
#   less install-linux.sh && sh install-linux.sh
# It downloads this release's archive, checks its SHA-256 against the release's list, unpacks it in a temporary
# folder and runs its install.sh (for this user, no root). Everything sits in main(), called on the last line, so a
# download cut short runs nothing. The release job writes the tag below.
set -eu

main() {
    tag="@TAG@"
    base="https://github.com/tomcoolpxl/CoolSynth/releases/download/$tag"
    archive="CoolSynth-linux-x64-$tag.tar.gz"
    sums="CoolSynth-linux-x64-sha256-$tag.txt"

    if [ "$(uname -s)" != "Linux" ] || [ "$(uname -m)" != "x86_64" ]; then
        echo "CoolSynth's Linux build is for 64-bit Intel and AMD (x86_64); this is $(uname -s) $(uname -m)." >&2
        exit 1
    fi
    if [ "$(id -u)" -eq 0 ]; then
        echo "Run this as yourself, not with sudo: CoolSynth installs into your home folder." >&2
        exit 1
    fi
    if command -v curl > /dev/null; then
        fetch() { curl -fsSL -o "$2" "$1"; }
    elif command -v wget > /dev/null; then
        fetch() { wget -q -O "$2" "$1"; }
    else
        echo "Needs curl or wget." >&2
        exit 1
    fi

    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT INT TERM
    echo "Downloading CoolSynth $tag..."
    fetch "$base/$archive" "$work/$archive"
    fetch "$base/$sums" "$work/$sums"
    (cd "$work" && grep " $archive\$" "$sums" | sha256sum -c --quiet -) || {
        echo "The download does not match its SHA-256: nothing installed." >&2
        exit 1
    }
    tar -xzf "$work/$archive" -C "$work"
    bash "$work/CoolSynth-$tag/install.sh"
}

main "$@"
