# ASIO licensing for CoolSynth

Research for enabling ASIO in the Windows app under Steinberg's own licence, and how permissively licensed projects handle ASIO.
Every page and file below was read on 2026-12-04.

I am not a lawyer, and neither is the reader. Nothing here is legal advice.
Each point says either what a text says (with its section and address) or what I infer from it; inferences are marked "I infer".
Licence wording is paraphrased closely with section numbers rather than copied at length; the full texts are at the addresses under Sources.

## What Steinberg's licence asks

Since when
- Steinberg moved ASIO from a proprietary-only licence to a dual licence on 15 October 2025: the proprietary licence or GPLv3, side by side (press release of that date).
- The current SDK is 2.3.4, dated 2025-10-15; the agreement in it is the Steinberg ASIO SDK Licensing Agreement 2.0.5, version 2.3.4 of 15.10.2025; the usage guidelines are for SDK 2.3.4 of 16.10.2025 or higher.

The dual-licence notice (the SDK's LICENSE.txt, also carried verbatim in JUCE's `JUCE.spdx.json`)
- A project may pick either licence, case by case, commercial or not.
- Under the proprietary option the SDK may not be distributed in part or whole without Steinberg's prior written agreement, and Steinberg's name may not be used to promote the product.
- Under the proprietary option the developer must hold a copy of the agreement signed by Steinberg before publishing the software.

The proprietary agreement (Steinberg ASIO SDK Licensing Agreement 2.0.5)
- §2.1 grants the right to develop an application that hosts ASIO drivers and to publish, sell or otherwise distribute it under the licensee's own brand.
- §2.3 forbids distributing the SDK or parts of it as a developer kit in any way, naming integration in a framework and the Internet as examples; it also forbids re-working the SDK or the ASIO specification (the API, its calling sequences) and reverse-engineering.
- §2.4 and §2.5: a modified SDK may not be distributed without Steinberg's agreement; extensions must be described as the licensee's extension to the Steinberg ASIO 2.3 SDK.
- §2.7: a product distributed under a third party's name needs that third party to sign up to the agreement too.
- §3.1b, for a downloaded product: show "ASIO" and Steinberg's notice, or the ASIO Compatible logo and the notice, in an About box and/or a splash screen and/or all documentation, and bundle at least one such document with the product.
- §3.1c, in any case: the logo and notice on a legal or imprint web page; the notice on any document, package, web page, advert or publication that mentions ASIO; on product web pages (a linked sub-page such as a specification page is enough there); and in every About box or splash screen that mentions any other third party.
- §3.1j: keep records of the use of the ASIO mark by country, year and product, and hand them over on request; this falls away while all the licensee's ASIO products together have fewer than 1000 users.
- §3.1k gives the notice as ASIO being a trademark of Steinberg, registered in Europe and other countries.
- §4: no fees or royalties.
- §9.1: the agreement takes effect only when both parties have signed. §9.3: Steinberg may end it with 36 months' notice; §9.5: at once after an uncured breach of 14 days.
- §10.2: the licensee consents to Steinberg using the personal data from the licence. §10.6: German law, courts in Hamburg.
- Nothing in the agreement asks for the product to be closed source; the dual-licence notice says either option may be used, commercial or not.

The usage guidelines (Steinberg ASIO Usage Guidelines, in SDK 2.3.4)
- §1b: the logo on every web page that references or promotes the product; a site-wide footer or imprint alone is not enough.
- §1c: the logo in all product documentation, or the attribution where space is short.
- §1e: the logo in the About box or an equivalent (help menu, splash).
- §1f, for downloads: if ASIO is used or switched on by default, the logo in the About box and/or splash screen; if ASIO is only switched on by hand, the logo in every dialog that enables or configures ASIO.
- §3: a compatibility claim needs the product really to be built with the SDK and the logo near the claim.
- §6, §7, §13: "ASIO" may follow a product name in plain type ("for ASIO"), never in a company name, never blended into new words.
- §15: the first use of "ASIO" in product material carries ®, and all credits and documentation carry the attribution "ASIO is a registered trademark of Steinberg Media Technologies GmbH."
- The FAQ gives the same attribution line; the agreement's §3.1k gives the longer form. I infer that using the guidelines' line, which is the newer text, is safe, and that adding "registered in Europe and other countries" costs nothing.

Steinberg's licensing FAQ (forum, posted 21 October 2026)
- 01.1 says the proprietary licence is the one for a proprietary or closed-source product, hosts included; open-source use should check the open-source terms.
- 01.2: royalty-free, no fee of any kind.
- 01.3 and 01.4: an individual may sign in their own legal name, without a company; a brand name is not a legal person.
- 01.5 to 01.8: send the signed PDF to sdklicenseagreements@steinberg.de; electronic signatures are accepted; Steinberg countersigns and returns it; no reminder in the first 30 days.
- 02.1 and 02.2: develop and test before countersignature, but finish the licensing before any external build, free betas included.
- 02.3: one agreement covers every product of the licensee.
- 03.1: using ASIO through JUCE or PortAudio is not prohibited; the SDK itself must not be passed on as a reusable toolkit.
- 03.2: a host that only talks to existing drivers still needs the licence.
- 04.3: no certification or approval step.
- An open-source project waiting for countersignature reported five to nine weeks of silence (xjmusic issue 563); that is one report, not Steinberg's figure.

The GPLv3 variant (Steinberg's open-source page and the SDK README)
- ASIO is offered under GPLv3; the name and logo are optional and not covered by the GPL; if used, the trademark rules apply as under the proprietary licence.
- A product may switch to GPLv3 only if it is released under GPLv3 terms, source code included.

The points asked about
- Signing: yes, for the proprietary option, countersigned before the first public build.
- Logo and notice: yes, About box or splash or bundled documentation, and the settings dialog if ASIO is opt-in (guidelines §1f); web pages and docs as above.
- SDK headers in a public repository: not under the proprietary option (§2.3); allowed under GPLv3 with the GPL's terms, which is how JUCE carries them.
- Binaries from an MIT project: the agreement has no closed-source condition and the dual-licence notice allows either option, commercial or not; the FAQ frames the proprietary option for closed products. I infer it is allowed, but it is the first question to put to Steinberg (below).
- Redistributing the SDK's source: no under the proprietary option; yes under GPLv3. The SDK's `host/` helpers (`asiodrivers.cpp` and friends) carry a BSD-style licence of their own; JUCE does not use them.

## What JUCE asks and what this repository states

What JUCE 9 ships
- `external/JUCE` is JUCE 9.0.5 (`juce_StandardHeader.h`), a git submodule pointing at `juce-framework/JUCE` (`.gitmodules`); this repository does not hold a copy of JUCE itself.
- JUCE bundles three SDK headers, `asio.h`, `asiosys.h` and `iasiodrv.h`, in `modules/juce_audio_devices/native/asio`; each says it is under the LICENSE file of Steinberg's SDK. That LICENSE file is not beside them; its text is in `JUCE.spdx.json`.
- `JUCE.spdx.json` lists the ASIO SDK 2.3 as `LicenseRef-Steinberg-ASIO OR GPL-3.0-only`, vendored in that folder.
- JUCE's change list for 8.0.11 says the ASIO SDK files are now included directly, under GPLv3 (`CHANGE_LIST.md`); KVR reported it on 2 December 2025; the JUCE team announced the bundling on the forum on 21 October 2025.
- `juce_audio_devices.h` (lines 124-149): `JUCE_ASIO` defaults to 0; turning it on makes the program depend on Steinberg's files, and the program must follow their licence; `JUCE_ASIO_USE_EXTERNAL_SDK=1` makes JUCE use an `iasiodrv.h` found on the include path instead of the bundled one.
- So at build time `JUCE_ASIO=1` on the standalone target is all that is needed; nothing has to be downloaded. I infer that JUCE passes the headers on under the GPLv3 option, and that a JUCE user not under the GPL needs Steinberg's proprietary licence for any binary built with them; JUCE grants nothing about ASIO itself.

JUCE's own licence
- `external/JUCE/LICENSE.md`: the modules are dual-licensed, AGPLv3 or the JUCE 9 End User Licence Agreement; whoever does not use the AGPLv3 accepts the EULA.
- The JUCE 9 EULA was published on 17 June 2026. Tiers (§1.2): Starter, free, up to $20,000 a year; Indie, up to $300,000; Pro, no limit; Educational, free, education only.
- §1.2.1: for an individual the limit counts all revenue from using JUCE, donations, sponsorship and advertising included.
- §1.7: everyone who contributes to code that depends on JUCE needs a licence seat.
- §1.13: Starter, Indie and Pro may not be mixed in one product.
- §1.17: JUCE may not be distributed on its own.
- §2.3: the licensee must not let JUCE become subject to an open-source licence that requires, as a condition, that JUCE or software combined or distributed with it be disclosed in source form, licensed for making derivative works, or redistributable at no charge.
- The licensing FAQ on juce.com: without the AGPLv3 a JUCE licence is needed for as long as closed-source binaries containing JUCE are distributed.

What this repository states
- `LICENSE`: MIT.
- `README.md`, section License: "CoolSynth's own code is MIT licensed (see `LICENSE`). It's built with JUCE 9 under the free Starter licence."
- `THIRD_PARTY_NOTICES.txt`: built with JUCE 9 under the Starter licence of the JUCE 9 EULA, with JUCE's bundled libraries, Open303 (MIT) and the VST3 SDK (MIT) listed.
- `DECISIONS_LOG.md` D209 records the user's pick of JUCE's Starter licence over AGPLv3; `docs/research/tempo.md` already notes that the app is MIT code built under a proprietary JUCE licence.
- `GEMINI.md` says nothing about licences. `CMakeLists.txt` adds `external/JUCE` and sets no ASIO flag.
- The project's own code subclasses JUCE's standalone window and holder (`src/standalone/CoolSynthStandaloneApp.cpp`); I found no JUCE source copied into MIT-licensed files.

Do they fit together
- I infer yes, for the code as it stands: MIT asks nothing of the kind §2.3 forbids (no source disclosure, no licensing of derivatives, no free redistribution as a condition), so MIT source plus a binary under JUCE's Starter licence is consistent.
- What the shipped Windows binary really is, I infer: a JUCE Starter product with MIT parts, not an open-source binary. That is why Steinberg's proprietary ASIO licence fits it, and why GPLv3 ASIO does not (next point).
- GPLv3 ASIO and JUCE Starter do not fit: the GPL would require the whole binary's source, JUCE included, under GPL terms, which §2.3 forbids. GPLv3 ASIO would mean moving JUCE to its AGPLv3 option. The user's choice of Steinberg's own licence is the one consistent with the Starter licence.
- Gaps, not conflicts: the README does not tell people who build CoolSynth from source that their build needs their own JUCE licence (Starter or AGPLv3) and, with ASIO on, their own Steinberg agreement; outside contributors each need a JUCE seat (§1.7); donations count toward the $20,000 (§1.2.1).

## What permissive projects do

PortAudio (MIT-style licence)
- Supports ASIO as an option, off by default (`PA_USE_ASIO`, `CMakeLists.txt`).
- The SDK is not in the tree; CMake downloads the zip from steinberg.net/asiosdk at configure time, with a comment that the SDK may be downloaded and used free of charge but not redistributed.
- `src/hostapi/asio/ASIO-README.txt` tells users to fetch the SDK from Steinberg and says Steinberg does not permit its source to be distributed.
- The project ships no binaries. Nothing in the repository reflects the GPLv3 option yet.

portaudio-binaries (spatialaudio, MIT), the DLLs behind python-sounddevice
- Ships prebuilt Windows DLLs with ASIO built in (`*-asio.dll`) beside plain ones, built in GitHub Actions.
- Notice: credits the Steinberg Audio Stream I/O API to Steinberg Media Technologies GmbH and links Steinberg's developer page; no logo, no trademark line.

RtAudio (MIT-like licence)
- Supports ASIO, enabled by default when detected.
- Has carried the SDK's files in its own `include/` folder since 2007, updated to 2.3 in 2018 (`asio.h`, `asiodrivers.cpp`, `iasiodrv.h` and others), from the 2013 SDK without any licence header.
- The author's stated reason (issue 252, 2020): making developers sign up with Steinberg only to compile was too onerous. Since 2021 `include/asioinfo.txt` points to Steinberg's SDK and agreement.
- No binaries. No change for the GPLv3 option. I infer those 2013 copies are covered by neither option as distributed: no GPL text comes with them, and the proprietary terms forbid passing them on.

miniaudio (public domain or MIT-0)
- No ASIO; Windows uses WASAPI, DirectSound or WinMM.
- The author said in 2021 (issue 133) that SDK material will never be included; ASIO would have to be a custom backend outside the library.

libsoundio (MIT)
- No ASIO; WASAPI only on Windows. Last pushed January 2025.

SDL (zlib)
- No ASIO backend today (`src/audio` has WASAPI and DirectSound).
- An issue opened on 16 October 2026 (16536) plans an ASIO backend, now on the 3.8.0 milestone; it says nothing yet about the SDK or licensing.

cpal (Rust, Apache-2.0)
- ASIO behind the `asio` feature, off by default; `asio-sys` takes the SDK from `CPAL_ASIO_DIR` or downloads it from Steinberg at build time; no SDK in the tree, no binaries.
- Issue 1299 (August 2026) proposes replacing `asio-sys` with azo; its author argues the proprietary licence blocks even the headers and that GPLv3 does not suit cpal's permissive licence. CamillaDSP's author wrote there that the SDK had forced his Windows builds to GPLv3 only, and that azo removed that.

azo (Rust, MIT, first released July 2026)
- A reimplementation of ASIO's driver COM interface that does not use the SDK, talking to installed drivers directly.

NAudio (.NET, MIT)
- Ships ASIO support on NuGet with no SDK at all: its own C# interop over the driver's COM vtable (`src/NAudio.Asio/AsioDriver.cs`).
- Notice (`src/NAudio.Asio/README.md`): ASIO is a trademark of Steinberg; the package only consumes drivers; whoever ships a product is responsible for any agreement about redistributing the SDK.

FlexASIO (MIT), an ASIO driver rather than a host
- Ships installer binaries built with the SDK.
- Notice: `LICENSE.txt` says the MIT licence covers only FlexASIO's own code and that the ASIO trademark and SDK fall under Steinberg's agreement; the README carries the same trademark line.

Microsoft's low-latency USB Audio driver (microsoft/low-latency-audio, MIT)
- An MIT repository that needs the SDK to compile and does not contain it.
- Its README says Microsoft's own licence with Steinberg does not pass to anyone building the source; everyone who contributes or compiles needs their own Steinberg agreement; any SDK files that slip in are excluded from the MIT licence. It is the clearest model of a notice for an MIT project.

For contrast, copyleft projects
- JUCE (AGPLv3 side) bundles the headers under GPLv3 since 8.0.11.
- Swanky Amp (GPL-3.0, JUCE) moved its free Windows standalone to the GPLv3 option in September 2026 and lists the SDK's licence, the BSD helpers and the GPLv3 text in its notices.
- OBS gained Steinberg as a sponsor with the change; WineASIO (LGPL) dropped the ASIO headers for its own definitions in June 2025.

What the GPLv3 option changed for permissive projects
- I infer: nothing usable. GPLv3 is copyleft, so a permissive library cannot take it without turning every binary that includes ASIO into a GPL binary; the projects above kept the SDK out of their trees, left ASIO off by default, or wrote their own interop. The real change in 2026 is the clean-room route (azo, NAudio's older one) and SDL's plan.

## Alternatives

Windows' own modes (Microsoft Learn, Low Latency Audio, updated 2025-03-26; this repository's `docs/design/LATENCY.md`)
- WASAPI shared, default: 10 ms buffers by default; the audio engine itself adds about 1.3 ms since Windows 10. JUCE's "Windows Audio" ignores the chosen buffer size in this mode.
- WASAPI shared, low latency (IAudioClient3; JUCE's "Windows Audio (Low Latency Mode)"): periods as small as the driver allows; Microsoft's inbox HD Audio driver allows 128 to 480 samples (2.66 to 10 ms at 48 kHz). Other apps keep sharing the device. Depends on the driver declaring small buffers.
- WASAPI exclusive (JUCE's "Windows Audio (Exclusive Mode)"): bypasses the audio engine; the period is the chosen size or the device's minimum, often 2.67 to 3 ms; no other app can use the device meanwhile.
- Against ASIO: at 128 samples and 48 kHz, LATENCY.md estimates key to sound at about 9 to 10 ms for both exclusive and ASIO, in line with Sound On Sound's ASIO measurements (7.8 to 9.7 ms at 128 samples, 44.1 kHz).
- I infer that ASIO's real advantage is on pro interfaces whose WASAPI driver offers only large periods or none of the low-latency mode; that is to be measured on the development machine's interface, not assumed.

Clean-room host code
- NAudio (C#, MIT) and azo (Rust, MIT) talk to ASIO drivers without the SDK. WineASIO (LGPL) does the same on the driver side.
- I found no permissively licensed C++ header that replaces `iasiodrv.h` for JUCE. Writing one would be new work in CoolSynth.
- Standing, as I read it: a project that never signs Steinberg's agreement is not bound by its §2.3 ban on re-working the API, but the ASIO name stays a trademark, and whether the interface definitions can be reproduced (copyright, the EU's interoperability exception) is a lawyer's question. A project that signs the agreement may not also re-work the API (§2.3), so the two routes exclude each other.

Coming from Microsoft
- An in-box USB Audio Class 2 driver with an ASIO interface, built with Yamaha and Qualcomm, is in preview (microsoft/low-latency-audio). It gives class-compliant interfaces an ASIO driver, but a host still needs ASIO host support to use it.

## What a GPLv3 choice would mean

Under GPLv3 every Windows binary that contains the SDK must ship with, or offer, the complete corresponding source under GPLv3-compatible terms, JUCE included, so JUCE would have to be used under its AGPLv3 option and the Starter licence dropped for that binary (EULA §2.3, §1.13). CoolSynth's own files could stay MIT in the repository, but the app as distributed would be an AGPLv3 work: anyone receiving it may share and change it under the AGPLv3, the VST3 and CLAP plugins built from the same code would raise the question of mixing licences, and the ASIO name and logo would still follow Steinberg's trademark rules. No signature would be needed.

## What CoolSynth would have to do to ship ASIO under Steinberg's licence

- The user signs the Steinberg ASIO SDK Licensing Agreement 2.0.5 in their own legal name (FAQ 01.3), with the technical contact filled in, and sends the PDF to sdklicenseagreements@steinberg.de.
- Wait for the countersigned copy before any public build with ASIO, betas and nightlies included (§9.1, FAQ 02.1, 02.2); keep the countersigned copy out of the repository.
- Until then, keep ASIO out of every published binary: no `JUCE_ASIO=1` in release or CI artifacts that anyone can download.
- Set `JUCE_ASIO=1` on the standalone target only; the VST3 and CLAP plugins do not need it.
- Choose where the headers come from: JUCE's bundled copies, or `JUCE_ASIO_USE_EXTERNAL_SDK=1` with Steinberg's 2.3.4 zip fetched at build time and never committed. The second keeps the provenance plainly Steinberg's own; which one is acceptable is a question for Steinberg (below).
- Never commit SDK files, the logo artwork or the agreement PDFs to the repository (§2.3).
- Add the ASIO Compatible logo and the line "ASIO is a registered trademark of Steinberg Media Technologies GmbH." in the app: in every dialog that enables or configures ASIO if ASIO stays opt-in, or in an About box or splash screen if ASIO becomes the default device (guidelines §1e, §1f). The app has no About box today.
- If an About box is added later and names any other third party (JUCE, Open303), it must carry the ASIO line too (§3.1c).
- Add the logo and the line to the bundled documentation (the installer's notices or a README beside the app), with ® on the first "ASIO" (§3.1b, guidelines §15).
- Add the logo and the line to `README.md` and to every release page and web page that presents the Windows app, not only a footer (guidelines §1b, §4).
- Add a Steinberg section to `THIRD_PARTY_NOTICES.txt` and `tools/release/make_notices.py`: the trademark line and that the ASIO SDK is used under Steinberg's proprietary licence.
- Say in `README.md`, as Microsoft does, that the MIT licence does not cover the ASIO SDK, and that anyone who builds and distributes CoolSynth with ASIO needs their own Steinberg agreement (and their own JUCE licence).
- Call it "ASIO" only as a device type or "for ASIO"; never "ASIO" in a product, preset or feature name (§3.1i, guidelines §6, §13).
- Keep a simple record of where ASIO is shown, by year and country of release, in case CoolSynth passes 1000 users (§3.1j).
- Read the agreement's annex (the usage guidelines) in the SDK zip once the countersigned copy arrives, in case Steinberg sends a newer version.

## Open questions only a lawyer or Steinberg can answer

- May an open-source MIT project, whose binary is a JUCE Starter product, use the proprietary licence, given FAQ 01.1 frames it for closed-source products?
- Does building with JUCE's bundled headers, which JUCE received and passes on under GPLv3, count as using the SDK under the proprietary licence once the agreement is signed, or must the headers come from Steinberg's own zip?
- Does CI that downloads the SDK zip on a GitHub-hosted runner for each build count as distribution under §2.3?
- Which notice wording is binding: §3.1k's or the guidelines' §15 and FAQ 04.1's?
- Does the opt-in rule (logo in every dialog that configures ASIO) apply to JUCE's stock audio settings dialog, and is the small logo with the line beneath it enough there?
- Does every page that mentions CoolSynth's Windows app (the GitHub README, release notes, issue templates) count as a product web page that needs the logo?
- Do forks that rebuild the app with ASIO fall under §2.7 (third-party names), and should the README say more than that they need their own agreement?
- Would shipping the standalone under AGPLv3 (for GPLv3 ASIO) while the plugins stay under JUCE Starter breach EULA §1.13?
- Is a clean-room C++ ASIO interface, written without the SDK and never signing the agreement, lawful in the EU, and could CoolSynth then still say "ASIO" in its device list?

## Sources

All read on 2026-12-04.
- Steinberg press release, 15 October 2025: https://ocl-steinberg-live.steinberg.net/_storage/asset/808575/storage/master/Press%20Release%20-%202025-10-15%20-%20OBS%20Partnership-%20EN.pdf
- Steinberg, proprietary SDK page: https://www.steinberg.net/developers/prorietary-sdk/
- Steinberg, open-source ASIO page: https://www.steinberg.net/developers/asiosdk-open/
- Steinberg ASIO SDK Licensing Agreement 2.0.5: https://download.steinberg.net/sdk_downloads/Steinberg%20ASIO%20Licensing%20Agreement.pdf
- SDK download (redirects to ASIO-SDK_2.3.4_2025-10-15.zip): https://www.steinberg.net/asiosdk
- Steinberg ASIO Usage Guidelines, SDK 2.3.4, and the SDK README and host helpers, read from a GitHub copy of the SDK (not Steinberg's own host): https://github.com/audiosdk/asio
- Steinberg forum, ASIO SDK Proprietary Licensing FAQ: https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024
- heise, 29 October 2025: https://heise.de/-10963451
- JUCE 9 EULA: https://juce.com/legal/juce-9-licence/
- JUCE licensing FAQ: https://juce.com/get-juce/
- JUCE forum, FR: Bundle ASIO: https://forum.juce.com/t/fr-bundle-asio/67370
- KVR, JUCE 8.0.11, 2 December 2025: https://www.kvraudio.com/news/juce-8-0-11-now-available-65579
- In this checkout: `external/JUCE/LICENSE.md`, `external/JUCE/JUCE.spdx.json`, `external/JUCE/CHANGE_LIST.md`, `external/JUCE/modules/juce_audio_devices/juce_audio_devices.h`, `external/JUCE/modules/juce_audio_devices/native/asio/`, `LICENSE`, `README.md`, `THIRD_PARTY_NOTICES.txt`, `.gitmodules`, `CMakeLists.txt`, `DECISIONS_LOG.md` (D209), `docs/design/LATENCY.md`, `docs/research/tempo.md`
- PortAudio: https://github.com/PortAudio/portaudio (`CMakeLists.txt`, `cmake/modules/FindASIO.cmake`, `src/hostapi/asio/ASIO-README.txt`)
- portaudio-binaries: https://github.com/spatialaudio/portaudio-binaries
- RtAudio: https://github.com/thestk/rtaudio (`LICENSE`, `include/`, `include/asioinfo.txt`), issue 252: https://github.com/thestk/rtaudio/issues/252
- miniaudio: https://github.com/mackron/miniaudio, issue 133: https://github.com/mackron/miniaudio/issues/133
- libsoundio: https://github.com/andrewrk/libsoundio
- SDL: https://github.com/libsdl-org/SDL, issue 16536: https://github.com/libsdl-org/SDL/issues/16536
- cpal: https://github.com/RustAudio/cpal, issue 1299: https://github.com/RustAudio/cpal/issues/1299
- azo: https://github.com/LastExceed/azo and https://crates.io/crates/azo
- NAudio: https://github.com/naudio/NAudio (`src/NAudio.Asio/README.md`, `src/NAudio.Asio/AsioDriver.cs`)
- FlexASIO: https://github.com/dechamps/FlexASIO (`LICENSE.txt`, `README.md`)
- Microsoft low-latency-audio: https://github.com/microsoft/low-latency-audio (via https://aka.ms/asio)
- Swanky Amp, PR 84: https://github.com/resonantdsp/SwankyAmp/pull/84
- xjmusic, issue 563: https://github.com/xjmusic/xjmusic/issues/563
- WineASIO: https://github.com/wineasio/wineasio
- Microsoft Learn, Low Latency Audio: https://learn.microsoft.com/en-us/windows-hardware/drivers/audio/low-latency-audio
