# The library release: what it holds, the user's questions, the builder's calls

The second sound release of WP18's sound track: the recorded instruments packed again and uploaded.
Written 2026-12-11 from the repository, the measured results in `library/` beside this paper, and the sources at the end. Nothing was measured anew, built or run.

The questions below are ready to ask as pick lists, the recommended option first.
Everything after them is the builder's to settle without the user.

## What the release holds

The library as players have it: the seven 0.3.0 zips of 2026-11-18 on the dataset `tomccargo/coolsynth-instruments`, 2,714 MB in all.
- 40 instruments, 76 styles, 2,213 manifest rows over 2,211 FLAC files; 3.74 GB in sample memory (`library.index`).
- The installer (`installer/Instruments.iss`), the Mac package (`installer/macos/package.py`) and "Sound runs" (`Install-CoolSynthReleasedLibrary` in `scripts/ci/Common.ps1`) all read the zips' addresses and SHA-256 from `Instruments.iss`.
- Every address is `resolve/main/CoolSynth-Instruments-<family>-v0.3.0.zip`: the version is in the file's name.
- The local copies in `build\library-release\` are the published ones (plucked's SHA-256 matches `Instruments.iss`).

Found while reading for this paper: every zip carries each recording twice.
- `package_library.py` zips the whole family folder, so each style holds its FLAC files and its `style.cspack`, stored uncompressed.
- The keys zip: 496 MB of FLAC and 489 MB of packs. The whole library: 1,326 MB of FLAC, 1,262 MB of packs.
- The app reads only the pack when one is there (`planStyle` in the engine's `SampleLibrary.cpp`); the FLAC files are never read by a player's CoolSynth.

### The channels

D426 and D454 named five instruments whose channels sit apart: Tuba, Marimba, Wine Glasses, Recorders, Balafon.
- The rule: `library/align_rule.py`, a whole-sample shift of the lagging channel by the measured delay, when it lowers the mono loss by 0.5 dB or more.
- Over the five (`library/align_results.txt`): 100 recordings move in 10 styles.
  - Tuba: all 23 move, 0.93 to 1.84 ms; mono loss median 4.3 to 0.5 dB, worst 7.8 to 1.5; correlation median -0.28 to +0.80.
  - Marimba 18 of 30, mono loss median 2.1 to 0.4; Balafon 29 of 36, worst 8.0 to 1.1; Wine Glasses 6 of 8; Recorders 24 of 50.
  - Recorders' and Wine Glasses' 1.0 to 1.5 ms are a period of the note, not a delay; each note needs 0.1 to 1.3 ms.
  - Loop seams unchanged (the worst added step 0.0043 to 0.0040 of a frame step); a fractional shift would gain at most 0.023 dB more.
- Over the other 60 stereo styles (`library/align_others.txt`, summary at its line 2142): 51 styles have notes the rule would move.
  - Worst: Old Upright 51 of 82 notes, Yamaha Upright 45 of 68, Steinway 52 of 126, Folk Harp 44 of 58.
  - In these the delay changes from note to note (Steinway -1.00 to +2.61 ms): the rule's own test finds no single place (49 of the 60 styles in that file).

### The one-shot ends

- 1,324 one-shot zones; 389 end above -60 dBFS as played, with the manifest's gains (`library/zone_fade_guard12.txt`, first line). The 90 of TODO 48 were measured on the files without the gains.
- The rule: `library/zone_fade2.py`, a fade straight in dB, 60 dB deep, over the last 0.5 s, at most a quarter of the zone, shorter where the recording itself falls 12 dB in its last 60 ms.
  - Set by 0.5 s 289 zones, by a quarter 74, by the guard 26. Every faded end lands at -79.6 dBFS or below as played.
  - The earliest start is 0.75 of a zone; the shallowest is 14.1 dB under the zone's loudest 50 ms (Tubular Bells A, 016).
- 19 styles: FM Keys' three styles 189 zones, Old Upright 53, Solo Violin spiccato 25 and pizzicato 22, Tubular Glock 21, Tubular Bells A 17, Folk Harp 16, the Cellos' and Violas' pizzicato 13 and 12, Glockenspiel 7, Dan Tranh 5, Yamaha Upright 3, and seven more with one or two.
- Frame counts stay: the fade changes samples, never lengths.

### Tuba's loop seams

- The engine's equal-power loop crossfade swells +0.4 to +2.3 dB through Tuba's seams, whose two windows correlate (`library/align_results.txt`, the third figure of each seam line).
- The crossfade is the engine's (`SampleGenerator.h`, `renderZone`), not the files': this item needs no upload.

### Old Upright's 005.flac

- Two manifest rows name it: velocities 0 to 60 and 0 to 80, both root 31.
- It is not a harmless double: the engine takes the first row whose velocities hold the note, in the sorted order (`SampleLibrary.cpp` near 181). Velocities 61 to 80 play 005 through the 0-80 row, not 006.
- It costs one recording's memory and download twice, 339,373 stereo frames, about 2 MB.

### The level spread between instruments

Two measures, two spreads.
- Middle C at full velocity, held 3 s, the loudest 400 ms (D445, D450): 76 styles from -21.09 LUFS (Vibraphone Bowed) to -1.42 (Double Bass Vibrato), median -11.52.
  - The middle half from -13.75 to -8.34; 38 of 76 within 3 dB of the median.
  - Middle C lies outside or at the edge of several instruments' ranges (Tuba -17.50, Balafon -19.7, Double Bass): the measure is a rough one.
  - The figures are in `build\wp09\t_b3b_library.log` lines 74 to 150, untracked; the test makes them again with `COOLSYNTH_MEASURE_LIBRARY=1`, group "Samples tab".
- The bank's own measure, the levelling tool's test chord in each instrument's range (D153): each Conservatory sound sits at master 0 and holds its instrument's level in its layer level.
  - Those layer levels run from -13 dB (Renaissance Organ) to +1.5 (Didgeridoo): 14.5 dB, the middle half from about -7 to -2 (`resources/presets/12-conservatory.csbank`).
  - Some may be held by the tool's peak limits rather than loudness; its CSV says which.
- The relations are not the recordings' own: each style's manifest already carries a gain from 0.56 to 6.75 (-5 to +16.6 dB) and a trim, set when the library was made.
- What the spread does now: every factory sound is levelled whole, so a sound never shows it. It shows when a player puts an instrument into a slot or changes a slot's instrument: up to 20 dB jumps.

### The factory sounds that play the library

51 of 209.
- The 40 Conservatory sounds, one instrument each.
- 4 with one instrument alone: Basic Sample, Sympathetic Ghost, Taped Grand, Bowed Haze.
- 7 that mix an instrument with other sources: Cartridge Balafon, Mallet Clocks (marimba and kalimba), Cello Undertow, Growl Undertow, Mandola Haze, Granular Sky, Fizz Melody.

## The user's questions

Five questions. Q1, Q2, Q3 and Q5 can be asked now. Q4 is asked again, with the files' names and sizes, when the zips are made.
Q1 does not hold up the upload: its recommended option changes the app, not the files.

### Q1. How should the up-to-20 dB level spread between the library's instruments be handled?

A, recommended: even the instruments in the app, and keep every existing sound as it sounds.
- Context: one gain per style in the app's instrument catalogue, not in the files, brings each style to one level, measured as the levelling tool measures (D153); an instrument's velocity layers and styles keep their relations.
  - The 51 factory sounds get the opposite gain written into the bank (the layer level, -60 to +6 dB; a slot's Level only reaches +1.9 dB over its default), so they sound as before; the levelling tool then asks nothing.
  - A player's saved sound or project from before is evened back at load, by the saved format's version.
  - A player's own file (D445) levels to the new common level.
- Consequence for the sound: an instrument picked or changed in a slot arrives at the level of the others, not up to 20 dB off; nothing that exists changes.
- For a player who has the library: nothing to download; the app alone changes, so the new app plays the old zips and the new ones the same way.
- Download and upload: none.
- Side effects: a saved-format raise (as every new parameter, GEMINI.md); a migration and its test; the user file target moves from -11.5 LUFS. The natural loudness of a quiet instrument against a loud one is gone for new picks, though the library's present relations are already its makers' gains, not nature's.
- Sources: Virtual Playing Orchestra equalises each sample's maximum; MPC Forums on keeping relations in the sampler rather than the files; D445 already levels a player's file to the library's middle.

B: keep the natural relations inside each family and even the families.
- Context: a strings, brass, winds and so on level; inside a family the relations of real instruments (a tuba louder than a recorder).
- Consequence: picks inside a family keep a realistic balance; across families no jump.
- For a player: as A if done in the app, nothing to download.
- Side effects: the real relations must come from somewhere, and the recordings do not hold them (VSCO and VCSL sessions of unknown gain, then the library's own gains of -5 to +16.6 dB): the builder would have to invent them. The same format raise and migration as A.
- Source: Orchestral Tools keeps natural volumes deliberately, with recordings made for it in one hall; this library was not.

C: keep the spread; an instrument picked into a slot sets that slot's Level from a table.
- Context: nothing changes in the engine; the panel's pick writes a Level.
- Consequence: loud instruments arrive lower; quiet ones can rise only 1.9 dB (Level runs 0 to 100 %, default 80 %), so the quietest stay up to 8 dB under.
- For a player: nothing to download; nothing saved changes, no format raise.
- Side effects: the Level knob shows odd starting values (a loud instrument near 25 %); a sound saved with one instrument and then changed by hand keeps the jump.

D: leave it as it is.
- Consequence: the jumps stay; the REVISIT line stays.
- No cost.

### Q2. Which styles get their two channels lined up?

A, recommended: the five instruments D454 named (Tuba, Marimba, Wine Glasses, Recorders, Balafon), 10 styles, 100 recordings.
- Context: a solo instrument heard from one side through a spaced pair; the measured delay puts it off centre and costs 2 to 8 dB in mono.
- Consequence for the sound: these instruments come to the middle of the stereo picture and keep their level in mono (Tuba's median loss 4.3 to 0.5 dB).
- For a player who has the library: brass, mallets and winds change; they come with the new version (Q3).
- Side effects: none measured on loops or starts (the head the shift drops is at most -40 dBFS, mostly under -60).
- Sources: DPA's microphone university (the time difference between the two microphones is what places a source; 1.1 ms already moves it well off centre); Virtual Playing Orchestra centres each sample; D454.

B: the five and the 51 other styles the rule would move.
- Context: pianos, harps, harpsichords, timpani, tubular bells, the solo violin, the tenor sax.
- Consequence: more mono loss saved (Yamaha Upright median 2.6 to 0.7 dB), but in these the delay changes along the keyboard: it is the spaced pair's picture of a wide instrument. The rule moves only some notes (Steinway 52 of 126), so neighbouring keys would jump between their place and the middle.
- For a player: nearly every family changes.
- Side effects: a picture to check note by note; no source found of a sample maker lining up a spaced pair note by note.

C: none.
- Consequence: the 2 to 8 dB mono loss of the five stays; D454's call is undone.
- For a player: the channels give no reason for new files (the one-shot ends still do).

### Q3. What do the new zips hold?

A, recommended: the packs only, with their manifests, sources and the index.
- Context: the app reads only `style.cspack` when it is there; the FLAC files in the zips are never read by CoolSynth.
- Consequence for the sound: none; the repairs are made in the packs (the builder's calls below).
- For a player who has the library: a new download of about 1.33 GB for all families instead of 2.7 GB; 2 to 3 minutes at a 100 Mbit/s line.
- Upload: about 1.33 GB.
- Side effects: other samplers cannot read the packs, so the new version is CoolSynth's alone; the FLAC files stay public in the 0.3.0 zips, which stay on the dataset. A player who installs over 0.3.0 keeps 1.3 GB of unread FLAC files unless the installer empties the family folders first (the builder's calls).

B: FLAC files and packs, the repairs written into both.
- Consequence: the dataset stays usable by other samplers, with the repairs.
- For a player: 2.7 GB again.
- Upload: about 2.7 GB, perhaps much less sent (unchanged files may not travel again, see the upload).
- Side effects: the repairs run twice (files and packs) and must agree to the bit.

C: as 0.3.0 made them, FLAC files unrepaired beside repaired packs.
- Consequence: the public FLAC files no longer match what CoolSynth plays. 2.7 GB. Not recommended.

### Q4. Who sends the new files to the dataset?

The files go out to the public from the user's Hugging Face account; that step is the user's to allow (D454, "named first, not done by the builder").

A, recommended: the user says yes in the chat to the named files; the builder sends them from this computer with the stored sign-in, as at 0.3.0 (D209: the user signed in, the agent uploaded).
- Consequence: the builder checks each file's SHA-256 on the dataset against its own, then commits `Instruments.iss`.
- Side effects: none beyond the publication itself.

B: the user runs the prepared script in their own terminal (`cash upload-library.sh`, written by the builder).
- Consequence: the same files, the same checks after; the user's terminal is busy for the upload's length.

C: the user drags the files onto the dataset's page in the browser.
- Not recommended: browser uploads of large files are reported failing at 1.2 GB (Hugging Face forum), the keys zip is 985 MB as now; no resume.

### Q5. Must a player's saved sounds and projects sound exactly as before with the new library?

A, recommended: their levels stay (Q1's migration); the repairs reach every sound, old and new.
- Context: the repairs are to the recordings themselves.
- Consequence: a saved sound or a DAW project with Tuba, Marimba, Wine Glasses, Recorders or Balafon sits in the middle of the stereo picture and keeps its level in mono; a one-shot held to its very end ends quieter, from at most -79.6 dBFS.
- For a player: nothing to do.
- Side effects: a bounce of an old project differs from its earlier bounce, in those instruments only.

B: keep the old recordings as styles of their own beside the repaired ones ("Tuba / Sustain" and a lined-up one); old sounds keep the old.
- Consequence: old sounds bit for bit as before.
- Side effects: two names where one serves; for the one-shot ends 19 styles twice, most of keys and strings: the download and the memory grow by about a third.

C: no repair to the recordings at all.
- Consequence: nothing changes and nothing is uploaded; the faults stay.

### The user's ear

No listening is needed for any of the five.
- The channels: the picture's place is measured (each note's delay between the channels, and its mono loss); the intent of Q2 A is a measured centre.
- The ends: measured to the sample (the faded end's level, the recording unchanged before the fade's start, the click detector on renders).
- The levels: measured as the bank is (D153), and Q1 A keeps every existing sound the same within the rounding of a float.
- A listening would become unavoidable only with Q2 B, to judge whether a piano's narrowed picture is acceptable; the recommendation avoids it.

## The upload: exactly what it asks of the user

What an agent prepares, up to the last step:
- Packs the library into a copy (the live `C:\ProgramData\CoolSynth\Library` and the 0.3.0 zips in `build\library-release\` stay as they are).
- Zips it with `tools/release/package_library.py` under the new version's name, writes the checksum file and the dataset card.
- Unpacks its own zips into a fresh folder with the same function "Sound runs" uses, and runs the levelling over the bank against that folder.
- Writes the new `installer/Instruments.iss` with `make_installer_instruments.py`, but does not commit it yet.
- Checks the sign-in with `hf auth whoami`.
- Writes the upload as one script and names to the user each file, its size and its SHA-256.

What the user does, in this order:
- Answers Q1 to Q5 (now).
- When the zips are named: makes sure this computer is signed in to the Hugging Face account that owns the dataset, `tomccargo`.
  - A stored sign-in with write rights is already there, from 0.3.0's upload (2026-11-18). Its short-lived part runs to about 2026-12-18 and the `hf` tool renews it from its stored refresh part; if `hf auth whoami` fails, the user runs `hf auth login` in their own terminal and signs in in the browser.
  - No token is ever typed into the chat.
- Says yes to the named files going out (Q4 A), or runs the script (Q4 B).
- Nothing else: no old file is deleted, nothing on the website changes.

The files: seven zips, the checksum file and `README.md` (the dataset card).
- Q3 A: about 1.33 GB. Q3 B: about 2.7 GB.
- New names (`...-v<version>.zip`) beside the 0.3.0 ones, which stay: every installer already out keeps downloading its own files, since each names its version.

How long, on a home line (the global median fixed upload was 51.5 Mbit/s in November 2024, Ookla via DataReportal; real throughput is lower):
- 1.33 GB: about 3.5 minutes at 50 Mbit/s, 9 at 20, 18 at 10.
- 2.7 GB: about 7 minutes at 50 Mbit/s, 18 at 20, 36 at 10.
- `hf upload` splits and resumes when run again; the computer stays on until it ends.
- If the dataset stores its files with Xet, only chunks it does not hold yet travel: the zips are stored uncompressed, so unchanged recordings in a pack may not be sent again. Not tried.

Does the library get a new version that old installs fetch whole? Yes.
- A player gets it by running the next release's installer. That installer downloads every ticked family whole, as every installer does now at each update: `Instruments.iss` has no check for what is installed (Inno Setup downloads a `download` file at each run).
- Per player: about 1.33 GB (Q3 A) or 2.7 GB (Q3 B), once.
- A delta against the old zips is not worth it: the zips hold FLAC data, which byte deltas compress poorly (zsync's paper on compressed files; bsdiff needs about 17 times the old file's size in memory).

The order of the release, because the addresses must exist before anything reads them:
- The builder packs, measures and makes the zips; the user answers and allows; the files go up and are checked on the dataset.
- Only then is the new `Instruments.iss` committed. Committed earlier, it would break "Sound runs" (the download fails) and any release tagged meanwhile, a UI release included, whose installer would point at missing files.
- Then "Sound runs" on the final tree, then the tag.

## What the builder settles alone

Each a recommendation with its source, the options not taken after it.

Where the repairs are made: in `CoolSynthPackLibrary`, on the decoded numbers, before the pack's bit-for-bit check; the FLAC files are not touched.
- The 0.3.0 FLAC files stay the masters, public in the old zips; a repack from them gives the same packs.
- Not taken: rewriting the FLAC files first (needed only with Q3 B).

Fade, never shorten: frame counts, loop points, `library.index` and the pack format stay.
- An older CoolSynth reads the new packs; a library mixed of old and new families stays valid.
- Not taken: trimming to a zero crossing (shortens; sizes change); the engine's 10 ms end fade alone (what leaves 389 loud ends).

The end fade as `zone_fade2.py` with the 12 dB guard: 0.5 s, straight in dB, 60 dB deep.
- Sources: the HISE forum (stopping a fade at -60 dB is "way to coarse" once effects lift the tail; this one ends at -79.6 dBFS or lower); Sound on Sound's "Sample Minded" (a longer fade at the end); Sound Forge's Auto Trim (fades around the cut against glitches).
- Not taken: a fixed 10 ms (the guard and a quarter of the zone handle the short ones); a fade to the noise floor (the floor differs per recording and the 12 dB guard already follows the recording's own fall).

The channels as `align_rule.py`, whole samples.
- A fractional shift gains at most 0.023 dB and needs an interpolating filter that bends phase or level (CCRMA, delay-line interpolation).

Old Upright's 005.flac: both rows stay.
- The 0-80 row decides velocities 61 to 80; taking it out would change the piano. The cost is about 2 MB.
- Not taken: one stream for two rows (a pack format change, which older apps could not read).

Tuba's seams: an engine change, the crossfade's law chosen per loop from the correlation of its two windows, gains adding to 1 when they correlate, equal power when they do not, as `PitchInsert.h` already does (near 714).
- Measured once per zone when the instrument is read: no pack format change, no upload.
- First a survey of the seam level over all looped zones (`align_others.txt` holds it for every stereo one).
- Sources: Sound on Sound (linear for correlated material; constant power bumps it); Audacity's crossfade (constant gain for correlated); Ardour's loop fades made linear for the same reason.
- Not taken: a linear law everywhere (dips 3 dB on uncorrelated loops); baking the crossfades into the files (needs the upload and changes the files before every loop).
- An engine commit: the 303 and 808 sessions are told.

The evening of Q1 A: measured with the levelling tool's chord, not middle C; the target is the median of the evened styles; Conservatory layer levels read from the bank, checked against the tool's CSV for those held by peaks.

The library's version name: the version of the app release that first ships it, as 0.3.0 did.

The installer, if Q3 A: empty a ticked family's folder before its zip unpacks (`[InstallDelete]` with the component), so the unread FLAC files go.
- To confirm in Inno Setup's help that `[InstallDelete]` takes `Components`; a failed download then leaves that family empty until the installer runs again.
- Not taken: leaving 1.3 GB of unread files on every disk.

For the lead to park, not this release: a version stamp per family, so a later installer skips families already current (an Inno `Check` function). Today every app update downloads the whole library again.

Papers that go stale with the new zips: README line 30 and `release.yml`'s release text ("2.6 GB for all of them"), WP20's "the 0.3.0 zips, about 2.7 GB", the dataset card (keep a line saying the 0.3.0 files remain).

## The checks for each kind of change

The test program's click, determinism and render-hash checks play stand-in sines, not the recordings (`ClickDetectorTests.cpp` near 957, `AudioScenarioTests.cpp` near 82).
So a change to the recordings is checked by the builder's own measures with the real library, locally.

The one-shot ends:
- Cheap: the fade measure over the packed copy (every faded end at -79.6 dBFS or below as played; every sample before the fade's start identical), seconds a style.
- Then each of the 19 styles through its Conservatory sound with Style set to it (a bank text, as `macros/fixlab.py` renders one), a note held past the zone's end, the click detector (`macros/detect.py`) on the render.
- The levelling tool `--only` on those sounds: it measures the loudest 400 ms, so it should ask nothing.

The channels:
- Cheap: `measure_align.py` over the packed copy (mono loss, correlation, the dropped head, the seams), as `align_results.txt`.
- Then renders of the sounds that play the five: their five Conservatory sounds, Mallet Clocks, Cartridge Balafon; the click detector on each; `--only` levelling.

Tuba's seams (an engine change):
- The engine's suite group for the Sample generator, with a new test of a correlated and an uncorrelated loop.
- The affected set: every factory sound that plays a looped style, most of the 51; render, click detector, `--only` levelling, determinism.

The evening of Q1 A:
- The affected set: all 51 factory sounds; each render against its render before, the difference under -100 dBFS; the levelling tool asks 0 dB of each.
- The migration: a saved sound and a project of 0.9.5 with library slots load and render as before; the Loading group.

The packing itself:
- `CoolSynthPackLibrary`'s own check (each recording decoded and compared); the index's sizes unchanged.
- The zips unpacked into a fresh folder by `Install-CoolSynthReleasedLibrary`, every style read by the app.

The broad set, after the release's last change: the levelling over the whole bank against the unpacked new zips, and the renders of all 51 library sounds through the click detector.

What "Sound runs" covers (WP20):
- Its levelling jobs download the zips `Instruments.iss` names, check each SHA-256, and fail if any sound needs more than 0.25 dB. Green, it proves the dataset holds exactly the packed files and that no level moved.
- Its click, determinism and app jobs play the stand-ins: they cannot see a change to the recordings.
- What must change when the library's version changes: nothing in `sound-runs.yml` or the scripts; the new `Instruments.iss` is the change, committed after the upload. WP20's size line goes stale; with Q3 A each levelling job downloads half as much. The runner's 14 GB of disk holds either.

## What I could not find out

- The user's upload speed, and Hugging Face's upload throughput from here.
- Whether the dataset stores with Xet and how much unchanged data it would skip.
- Whether the stored sign-in renews itself after 2026-12-18; `hf auth whoami` will say.
- The contents of the six published zips other than plucked: their local copies match in size, and keys was listed; the other hashes were not compared.
- Whether Inno Setup's `[InstallDelete]` takes a component condition; not read.
- That every installer run downloads the families again: read from the script and Inno's help, not tried.
- A loudness figure from Native Instruments (NKS), an official word from Spitfire, VSCO's own word on its levels: none found. Spitfire's "not normalised, around -6 dB" is from forum posts only.
- Any sample maker lining up a spaced pair note by note: none found.
- Which measure, middle C or the chord, agrees better with the ear: not knowable without listening, and Q1 A does not depend on it.
- The 76 middle-C figures live only in an untracked build log; a clean of `build\` loses them (the test makes them again).

## Sources

- Orchestral Tools, not normalising its samples: https://orchestraltools.helpscoutdocs.com/article/84-blending-with-other-libraries
- Virtual Playing Orchestra, each sample's maximum equalised and centred: http://virtualplaying.com/virtual-playing-orchestra/
- MPC Forums, keeping relative levels and correcting in the sampler: https://www.mpc-forums.com/viewtopic.php?p=1846618
- VSL forum, normalising and the balance between dynamics: https://forum.vsl.co.at/post/26804
- Spitfire's levels, forum reports only: https://www.kvraudio.com/forum/viewtopic.php?p=7630362 and https://vi-control.net/community/threads/gain-staging-templates-and-quiet-samples.109679/
- Native Instruments' community on levels across packs: https://community.native-instruments.com/discussion/comment/5086
- ITU-R BS.1770-5, 400 ms blocks and gating: https://www.itu.int/dms_pubrec/itu-r/rec/bs/R-REC-BS.1770-5-202311-I!!PDF-E.pdf
- EBU Tech 3341 and 3342, momentary and short-term loudness, loudness range: https://tech.ebu.ch/docs/tech/tech3341.pdf and https://tech.ebu.ch/docs/tech/tech3342.pdf
- Integrated loudness of files under 400 ms: https://ffmpeg.org/pipermail/ffmpeg-user/2020-September/050037.html
- HISE forum, end thresholds and fades: https://forum.hise.audio/post/106723
- Sound on Sound, "Sample Minded": https://www.soundonsound.com/techniques/sample-minded
- Sound Forge, Auto Trim/Crop: https://cdn.borisfx.com/borisfx/Documentation/soundforge/2026/en/content/proonly/auto_trim_crop.htm
- DPA, stereo recording techniques: https://www.dpamicrophones.com/mic-university/stereo-recording-techniques-and-setups
- Sound on Sound, mono compatibility: https://www.soundonsound.com/sound-advice/q-does-mono-compatibility-still-matter
- Auphonic, mono incompatibility handled by one channel: https://auphonic.com/blog/2021/05/04/automatic-mono-incompatibility-correction/
- CCRMA, delay-line interpolation: https://ccrma.stanford.edu/~jos/waveguide/Delay_Line_Interpolation.html
- Sound on Sound, linear or constant-power crossfades: https://www.soundonsound.com/sound-advice/q-should-use-linear-or-constant-power-crossfades
- Audacity, Crossfade Tracks: https://www.audacityteam.org/manual/effects/fading/crossfade-tracks
- Hugging Face, storage limits (free public storage best effort, 500 GB a file, under 100 files a commit, history counts): https://huggingface.co/docs/hub/storage-limits
- Hugging Face, downloads by revision: https://huggingface.co/docs/huggingface_hub/guides/download
- Hugging Face, uploads (`hf upload`, split and resumed): https://huggingface.co/docs/huggingface_hub/guides/upload
- Hugging Face, Xet deduplication: https://huggingface.co/docs/hub/xet/deduplication
- Hugging Face forum, a browser upload failing: https://discuss.huggingface.co/t/error-uploading-model-using-website-drag-and-drop-interface/76071
- Inno Setup, the `[Files]` section's `download` and `extractarchive`: https://jrsoftware.org/ishelp/topic_filessection.htm
- Native Instruments and Spitfire on updating libraries: https://community.native-instruments.com/discussion/comment/176396 and https://support.spitfireaudio.com/en/articles/11815313-how-can-i-redownload-a-product-or-update
- zsync on compressed files: https://zsync.moria.org.uk/paper/
- bsdiff's memory: https://manpages.debian.org/jessie/bsdiff/bsdiff.1.en.html
- Global median fixed upload, November 2024 (Ookla via DataReportal): https://datareportal.com/reports/digital-2025-sub-section-accelerated-access
