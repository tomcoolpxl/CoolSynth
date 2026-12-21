#!/bin/bash
# CoolSynth's one-line installer for the Mac, published on each release as install-macos.sh:
#   curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-macos.sh | bash
# or, to read it first:
#   curl -fsSLO https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-macos.sh
#   less install-macos.sh && bash install-macos.sh
# It finds the latest release, downloads its Mac zips and their SHA-256 list with curl, checks them, and installs for
# this user, without sudo, where the .pkg puts them: the app in ~/Applications, the plugins in
# ~/Library/Audio/Plug-Ins/VST3, CLAP and Components. Files curl downloads carry no quarantine mark, so macOS does not
# ask for Open Anyway (https://developer.apple.com/forums/thread/706442).
#   bash install-macos.sh [--no-app] [--no-vst3] [--no-clap] [--no-au] [--uninstall]
# --uninstall removes the same four bundles (or those not left out), whichever installer put them there; your sounds,
# settings and recorded instruments stay. Written for macOS's own bash 3.2; it reads nothing from its input, so it
# works piped. Everything sits in main(), called on the last line, so a download cut short runs nothing.
set -euo pipefail

repo="https://github.com/tomcoolpxl/CoolSynth"

say() { printf '%s\n' "$*"; }
die() { printf 'CoolSynth: %s\n' "$*" >&2; exit 1; }

# The folder a kind of bundle goes into, and the bundle's name.
folder_of() {
    case "$1" in
        standalone) printf '%s\n' "$HOME/Applications" ;;
        vst3) printf '%s\n' "$HOME/Library/Audio/Plug-Ins/VST3" ;;
        clap) printf '%s\n' "$HOME/Library/Audio/Plug-Ins/CLAP" ;;
        au) printf '%s\n' "$HOME/Library/Audio/Plug-Ins/Components" ;;
    esac
}
bundle_of() {
    case "$1" in
        standalone) printf '%s\n' "CoolSynth.app" ;;
        vst3) printf '%s\n' "CoolSynth.vst3" ;;
        clap) printf '%s\n' "CoolSynth.clap" ;;
        au) printf '%s\n' "CoolSynth.component" ;;
    esac
}

main() {
    local kinds="standalone vst3 clap au" uninstall=0 arg
    # ${1+"$@"}: bash 3.2 can call an empty "$@" unbound under set -u.
    for arg in ${1+"$@"}; do
        case "$arg" in
            --uninstall) uninstall=1 ;;
            --no-app) kinds="${kinds/standalone/}" ;;
            --no-vst3) kinds="${kinds/vst3/}" ;;
            --no-clap) kinds="${kinds/clap/}" ;;
            --no-au) kinds="${kinds/au/}" ;;
            *) die "unknown option $arg (use --no-app, --no-vst3, --no-clap, --no-au or --uninstall)" ;;
        esac
    done
    [[ -n "${kinds// /}" ]] || die "nothing left to do: every format was left out"

    [[ "$(uname -s)" == "Darwin" ]] || die "this installer is for the Mac; on Linux use install-linux.sh"
    [[ "$(id -u)" -ne 0 ]] || die "run this as yourself, not with sudo: CoolSynth installs into your home folder"
    if [[ " $kinds " == *" standalone "* ]] && pgrep -xq CoolSynth; then
        die "the CoolSynth app is running: quit it, then run this again"
    fi

    local kind
    if [[ $uninstall -eq 1 ]]; then
        for kind in $kinds; do
            local folder bundle
            folder="$(folder_of "$kind")"
            bundle="$(bundle_of "$kind")"
            # Never an empty piece: that would name the folder itself, or the root.
            [[ -n "$folder" && -n "$bundle" ]] || die "nothing known to remove for $kind"
            rm -rf "${folder:?}/${bundle:?}"
        done
        say "CoolSynth removed. Your own sounds, your settings and the recorded instruments (~/Music/CoolSynth)"
        say "are still there; delete them by hand if you want them gone."
        return
    fi

    # sysctl, not uname: a Terminal under Rosetta reports x86_64 on Apple silicon too.
    [[ "$(sysctl -n hw.optional.arm64 2> /dev/null || true)" == "1" ]] \
        || die "CoolSynth for the Mac needs Apple silicon (M1 or newer); this Mac has an Intel processor"
    local major
    major="$(sw_vers -productVersion | cut -d. -f1)"
    [[ "$major" -ge 13 ]] || die "CoolSynth needs macOS 13 or newer; this Mac has $(sw_vers -productVersion)"

    # The latest release's tag, from where GitHub's releases/latest page leads.
    local tag
    tag="$(curl -fsSLI -o /dev/null -w '%{url_effective}' "$repo/releases/latest")" \
        || die "could not reach GitHub to find the latest release"
    tag="${tag##*/}"
    [[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+ ]] || die "could not find the latest release (got '$tag')"

    # Global, not local: the EXIT trap runs after main has returned.
    work="$(mktemp -d)"
    trap 'rm -rf "$work"' EXIT
    trap 'exit 1' INT TERM

    local base="$repo/releases/download/$tag" sums="CoolSynth-macos-arm64-sha256-$tag.txt" zip
    say "Downloading CoolSynth $tag..."
    curl -fsSL --retry 3 -o "$work/$sums" "$base/$sums"
    for kind in $kinds; do
        zip="CoolSynth-macos-arm64-$kind-$tag.zip"
        curl -fsSL --retry 3 -o "$work/$zip" "$base/$zip"
        awk -v name="$zip" '$2 == name' "$work/$sums" > "$work/$kind.sha256"
        [[ -s "$work/$kind.sha256" ]] || die "$zip is not in the release's SHA-256 list: nothing installed"
        (cd "$work" && shasum -a 256 -c -s "$kind.sha256") || die "$zip does not match its SHA-256: nothing installed"
    done

    # Unpacked first, all of them, so a damaged zip changes nothing.
    for kind in $kinds; do
        mkdir -p "$work/$kind"
        ditto -x -k "$work/CoolSynth-macos-arm64-$kind-$tag.zip" "$work/$kind"
        [[ -d "$work/$kind/$(bundle_of "$kind")" ]] || die "$(bundle_of "$kind") is missing from its zip"
    done

    local folder bundle
    say "CoolSynth $tag installed:"
    for kind in $kinds; do
        folder="$(folder_of "$kind")"
        bundle="$(bundle_of "$kind")"
        mkdir -p "$folder"
        rm -rf "${folder:?}/$bundle"
        mv "$work/$kind/$bundle" "$folder/"
        say "  $folder/$bundle"
    done

    say "Restart your DAW, or rescan its plugins, to find the new version."
    say "The recorded instruments are not included: the .pkg from $repo/releases/latest"
    say "downloads them, or unpack their zips from https://huggingface.co/datasets/tomccargo/coolsynth-instruments"
    say "into ~/Music/CoolSynth."
}

main ${1+"$@"}
