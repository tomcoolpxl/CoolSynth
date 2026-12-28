# Installing CoolSynth

The short version is in the [README](../README.md#install). This page says where everything goes, how to update and remove it, and what happens with two copies.

## Windows

The setup program (`CoolSynth-Setup`, the `.exe`) installs for every user of the computer:
- the VST3 in `C:\Program Files\Common Files\VST3`, the CLAP in `C:\Program Files\Common Files\CLAP`
- the app in `C:\Program Files\CoolSynth`, with a Start menu entry
- the recorded instruments you tick, downloaded into `C:\ProgramData\CoolSynth\Library`

To update, run the newer setup program. To remove it, use Settings > Apps; that removes the recorded instruments too.

CoolSynth's screen runs in Microsoft's WebView2 runtime. It is part of Windows 11 and already on most Windows 10 computers. Where it is missing, the setup program says so on a page of its own and goes on, and CoolSynth says so in its window; Microsoft's [WebView2 download page](https://developer.microsoft.com/microsoft-edge/webview2/consumer/) has the Evergreen runtime's installer.

If CoolSynth's window shows a notice that its screen did not start, install or repair the WebView2 runtime, close other programs that use CoolSynth and open it again. The notice names a log file to send with a bug report.

### Getting Scoop

[Scoop](https://scoop.sh) is a free installer for Windows that works from PowerShell, without administrator rights. If you don't have it, open PowerShell (Start menu, type PowerShell) and paste these two lines, as [scoop.sh](https://scoop.sh) gives them:

```pwsh
Set-ExecutionPolicy -ExecutionPolicy RemoteSigned -Scope CurrentUser
Invoke-RestMethod -Uri https://get.scoop.sh | Invoke-Expression
```

Then install CoolSynth:

```pwsh
scoop bucket add tomcoolpxl https://github.com/tomcoolpxl/scoop-bucket
scoop install coolsynth
```

Scoop installs for your user only, with no administrator password. It links the VST3 into `%LOCALAPPDATA%\Programs\Common\VST3` and the CLAP into `%LOCALAPPDATA%\Programs\Common\CLAP`, and adds the app to the Start menu. `scoop update coolsynth` updates it and `scoop uninstall coolsynth` removes it. It has no recorded instruments: unpack their zips from the [instrument library](https://huggingface.co/datasets/tomccargo/coolsynth-instruments) into `C:\ProgramData\CoolSynth`.

Keep one of the two. With both, your DAW finds two copies of the plugins: hosts that follow [Steinberg's order](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Locations+Format/Plugin+Locations.html) use the VST3 in your user folder (Scoop's) first, others list both.

## Mac

Both ways install for your user only, with no administrator password, into the same places:
- the app in `~/Applications`
- the VST3, the CLAP and the Audio Unit in `~/Library/Audio/Plug-Ins/VST3`, `CLAP` and `Components`

The one line in Terminal downloads with `curl`, checks the files against the release's checksums and copies them in place. macOS asks nothing, because files downloaded that way carry no quarantine mark. It refuses an Intel Mac, and it stops if the app is open. Add `--no-app`, `--no-vst3`, `--no-clap` or `--no-au` after `bash -s --` to leave a format out:
```bash
curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-macos.sh | bash -s -- --no-au
```

The `.pkg` also downloads the recorded instruments you tick into `~/Music/CoolSynth`. It isn't signed, so macOS blocks it the first time: double-click it, click Done in the message, then open System Settings > Privacy & Security, scroll to Security and click Open Anyway beside CoolSynth-Setup. Since macOS 15, Control-click and Open no longer gets past this; on macOS 13 and 14 it still does.

As both use the same folders, a second install replaces the first; there is never a second copy. To update, run the one line again or open the newer `.pkg`.

To remove CoolSynth, either way:
```bash
curl -fsSL https://github.com/tomcoolpxl/CoolSynth/releases/latest/download/install-macos.sh | bash -s -- --uninstall
```

Without the `.pkg`, the recorded instruments come from the [instrument library](https://huggingface.co/datasets/tomccargo/coolsynth-instruments): unpack the zips into `~/Music/CoolSynth`.

## Linux

The one line installs for your user only:
- the app in `~/.local/bin/coolsynth`, with a menu entry
- the VST3 in `~/.vst3`, the CLAP in `~/.clap`
- `coolsynth-instruments`, which downloads or removes the recorded instruments, into `~/.local/share/CoolSynth/Library`; the one line asks which ones the first time

To update, run the one line again. To remove it, unpack the `.tar.gz` from the release and run `./install.sh --uninstall`. The `.tar.gz`'s `install.sh` is also the way to install without the one line.

The `.deb` and `.rpm` install for every user: the app in `/usr/bin`, the plugins in `/usr/lib/vst3` and `/usr/lib/clap`. Update and remove them with your package manager. The release's `PKGBUILD` builds an Arch package.

CoolSynth's screen needs WebKitGTK 4.1. The packages bring it in; with the one line or `install.sh`, install it yourself if it is missing: `libwebkit2gtk-4.1-0` on Ubuntu and Debian, `webkit2gtk4.1` on Fedora, `webkit2gtk-4.1` on Arch.

With both the one line's copy and a package's, VST3 hosts that follow [Steinberg's order](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Locations+Format/Plugin+Locations.html) use the one in `~/.vst3` first. Keep one of the two.

## Your DAW

After installing or updating, restart your DAW or let it rescan its plugins. Logic Pro, GarageBand and MainStage use the Audio Unit; if Logic does not list CoolSynth, rescan it in Logic's Plug-in Manager.

Removing CoolSynth leaves your own sounds and settings where they are, and on the Mac and Linux the recorded instruments as well.
