#!/usr/bin/env bash
# CoolSynth for Linux (D410): installs the app, the VST3 and the CLAP for this user, from the unpacked release
# archive this script sits in. No root needed.
#   ./install.sh               install, or update in place
#   ./install.sh --uninstall   remove what it installed (your sounds, settings and instruments stay)
# Where it goes: ~/.local/bin/coolsynth, ~/.vst3/CoolSynth.vst3, ~/.clap/CoolSynth.clap, and a menu entry.
set -euo pipefail

here="$(cd "$(dirname "$0")" && pwd)"
bin="$HOME/.local/bin"
vst3="$HOME/.vst3"
clap="$HOME/.clap"
data="${XDG_DATA_HOME:-$HOME/.local/share}"
apps="$data/applications"
icons="$data/icons/hicolor/512x512/apps"

remove_coolsynth() {
    rm -f "$bin/coolsynth" "$bin/coolsynth-instruments" "$clap/CoolSynth.clap" "$apps/coolsynth.desktop" "$icons/coolsynth.png"
    rm -rf "$vst3/CoolSynth.vst3"
    echo "CoolSynth removed. Your sounds (~/Documents/CoolSynth), settings (~/.config/CoolSynth) and instruments"
    echo "($data/CoolSynth) are still there; delete those folders by hand if you want them gone."
}

install_coolsynth() {
    for part in CoolSynth CoolSynth.vst3 CoolSynth.clap coolsynth.png coolsynth.desktop coolsynth-instruments; do
        if [[ ! -e "$here/$part" ]]; then
            echo "Missing $part next to install.sh: unpack the whole archive first." >&2
            exit 1
        fi
    done
    mkdir -p "$bin" "$vst3" "$clap" "$apps" "$icons"
    install -m 755 "$here/CoolSynth" "$bin/coolsynth"
    install -m 755 "$here/coolsynth-instruments" "$bin/coolsynth-instruments"
    rm -rf "$vst3/CoolSynth.vst3"
    cp -R "$here/CoolSynth.vst3" "$vst3/"
    install -m 755 "$here/CoolSynth.clap" "$clap/CoolSynth.clap"
    install -m 644 "$here/coolsynth.png" "$icons/coolsynth.png"
    sed "s|^Exec=.*|Exec=$bin/coolsynth|" "$here/coolsynth.desktop" > "$apps/coolsynth.desktop"
    if command -v update-desktop-database > /dev/null; then
        update-desktop-database "$apps" 2> /dev/null || true
    fi

    echo "CoolSynth installed:"
    echo "  the app       $bin/coolsynth (also in your applications menu)"
    echo "  the VST3      $vst3/CoolSynth.vst3"
    echo "  the CLAP      $clap/CoolSynth.clap"
    echo "  instruments   $bin/coolsynth-instruments (downloads the recorded instruments)"
    echo "Let your DAW rescan its plugins."
    case ":$PATH:" in
        *":$bin:"*) ;;
        *) echo "Note: $bin is not on your PATH; start CoolSynth from the menu, or add it to PATH." ;;
    esac

    # The recorded instruments (D565): asked here as the Windows and Mac installers do, when there is a terminal to
    # ask in (the one-line installer's own input is the script, so the question goes to the terminal itself).
    echo
    if { : < /dev/tty; } 2> /dev/null; then
        "$bin/coolsynth-instruments" || echo "The instruments can be downloaded later: coolsynth-instruments"
    else
        echo "Get the recorded instruments any time with: coolsynth-instruments"
    fi
}

case "${1:-}" in
    --uninstall) remove_coolsynth ;;
    "") install_coolsynth ;;
    *) echo "usage: $0 [--uninstall]" >&2; exit 2 ;;
esac
