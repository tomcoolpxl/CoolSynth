# The postponed sound work: measured results

The measured results of the sound work postponed by D456 and held in TODO 58 (D454's list, less the init sounds).
Copied from `build\sound-work\` (not tracked) on 2026-12-11, so that a clean of `build\` does not lose them.

The macro repairs of `macros/` are in the bank since 0.9.4 (below); the library's rules are not applied.

Left out of the copy: the audio (wav, the renderer's raw f32), the copied `CoolSynthRender.exe`, the build logs,
`__pycache__`, `macros/work/` (about 470 trial banks and 1.5 GB of renders, made again by the scripts), and the init
sounds' own scripts and render logs (that work is in the bank since 753ba54, D458).

## Applied in 0.9.4

The macro repairs went into the bank for 0.9.4, the first sound release since the new interface.

- `final.py` ran again on 2026-12-11 against the bank of the day, with a renderer built from that tree.
  - Every figure of all 18 sounds came out the same as in `final.txt` of 2026-12-06, to the last digit.
  - The bank of the day differed from `orig/` only in `00-workshop.csbank` (the inits); no repaired block had moved.
- Applied block by block by `apply.py` (in `build\sound-094\macros`, beside `patches.py`); exactly 19 blocks changed, the 18 and Acid's comment.
- Square Grit's tick at sample 51 and Moog Bass's at the note's end are in the still note too, so the sounds' own, not the repairs'.
- Siren's Snarl needs a saw at level 0 in G3, so its browser pill reads VA, not Filter (TODO 62).
- Acid, measured the same day: at velocity 110 Decay at rest and full up render identical to the bit; at 80, full up lifts the centroid from 235 to 445 Hz from 0.4 to 0.9 s, 2.3 dB louder.
- Fizz Melody with all macros up reads +4.0 dB in "Audio scenarios", whose stand-in violins sit higher than the real ones; with the library, +1.5 dB (Strings alone +0.9, `build\sound-094\fizz_d177.py`). The test says so for this sound.
- `render-hashes-0.9.4.txt` holds each sound's render hash at rest and with all macros up, from 0.9.4's full app run (`COOLSYNTH_RENDER_HASHES`): the reference a UI release compares with (WP18).

## macros/

The knob repairs of TODO 58's second and third bullets: Pure Sub's second knob, the eight knobs
`docs/research/factory-bank-fixes.md` left unrepaired, and the weak ones of "Other knobs that do almost nothing".

- `patches.py`: the repairs as line edits on the bank's text, sound by sound, with what each knob is measured by.
  - 18 sounds: 17 knob repairs and Pure Sub's second knob, unnamed until now, as Punch (a pitch envelope through env3).
  - Some old lines occur in several sounds of a file: apply block by block, not by search and replace on the file.
- `final.txt`, `final.json`: the last pass over `patches.py` (`final.py`), each sound as it is and repaired.
  - Each repaired sound 0 samples different at rest, the knob measured at rest and at 1, the click detector on a sweep
    and on a still note.
- `survey.txt`, `survey.json`: every knob of the task measured as it is (`survey.py`); ten of the weak ones work already.
- `cands3.txt` to `cands6c.txt`: the candidates tried on the way (`cands*.py` through `trial.py`).
- `orig/`: the bank the edits are written against, copied at the start.
  - `00-workshop.csbank` as at 09ea65f, before the init sounds; the other fourteen as in the bank then and since.
  - Before applying, check each old line against the bank of the day (`check_edits.py`).
- The other scripts are the measuring tools: `fixlab.py` (renders a sound's text, measures a macro), `evalfix.py`,
  `knobmeasure.py`, `meas.py`, `measure.py`, `audio.py`, `detect.py` (the click detector), `crackcheck.py`,
  `remeasure.py`, `render_all.py`, and three `dbg_*.py` looks at single sounds.
  - They expect `CoolSynthRender.exe` beside them and Python with numpy; usage is in each file's first lines.
- Not solved here: Basic Wavetable's Grit by the paper's Drive insert is never sample-exact at rest; Buzz Drop's Glide
  needs glide time as a modulation destination (an engine change), else Scoop.

## library/

The library's channels and loud one-shot ends, TODO 58's library bullet (D426, D454;
`docs/research/factory-bank-faults.md` near 72 to 110). Rules written to be ported to `tools/PackLibrary.cpp`;
nothing was packed.

- `align_rule.py`: the rule for lining up a stereo recording's two channels by its measured delay.
- `align_results.txt`: that rule over Tuba, Marimba, Wine Glasses, Recorders and Balafon, before and after
  (`measure_align.py`).
  - Recorders' and Wine Glasses' 1.0 to 1.5 ms are a period, not a delay; Tuba's mono loss median 4.3 to 0.5 dB.
- `align_others.txt`: the same over the other styles; 51 show the same channel delay.
- `zone_fade2.py`, `zone_fade_guard12.txt`: the one-shot end fade with a 12 dB tail guard, measured over every
  one-shot zone; 389 end above -60 dBFS as played (with the manifest gains), not 90.
  - `zone_fade.py`, `zone_fade.txt`: the first version, without the guard.
- `zone_survey.py`, `zone_survey.txt`: the survey of the zones that end loud.
- `explore_*.py`, `explore_*.txt`, `compare_rules.*`, `envelope_peek.py`: the explorations that led to the rule.
- `common.py`: shared helpers; reads the installed library at `C:/ProgramData/CoolSynth/Library` and writes nothing.
- Asides found on the way: the equal-power loop crossfade swells +1 to +2.4 dB through Tuba's loop seams; Old
  Upright's 005.flac is in two manifest rows and is packed twice.

## levels/

The levelling runs of the eight init sounds (D458, applied in 753ba54), kept as the reference for the levels.

- `basic.txt`, `basic2.txt`, `basic3.txt`: three passes over the Basics, the eight inits brought to -20 LUFS.
- `kit.txt`: Basic Kit, held at -26.1 LUFS by its downbeat's peak.

## test-runs/

The test runs TODO 58's first bullet cites, on the bank with the inits (renamed from `.log`, which git ignores).

- `t_V3_bank_files.txt`, `t_Determinism.txt`, `t_click_all.txt` (the click run over all 209 sounds); 0 failures.
