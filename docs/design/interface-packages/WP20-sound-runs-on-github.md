# WP20: the full sound runs on GitHub

The full sound runs move from the user's computer to GitHub, as a workflow of their own, "Sound runs" (`.github/workflows/sound-runs.yml`).
They stay a required step of a release that changes sound; a UI release needs none (D473).
The release pipeline stays build and package only (D457).

Written 2026-12-11. Nothing here has run on GitHub yet: the first run is the trial, started by the user's lead once the tree is final.

## What it does

Started by hand only, with two inputs: the ref to check (default `main`) and the configuration (default Release, the one the release ships; Debug is the one the local runs measured).
- One build job on `windows-2022` builds the engine's test program, the app's test program (which brings the VST3 it hosts) and the levelling tool, once.
- Fifteen test jobs, side by side on runners of their own, each run one shard of one run with the build's programs.
- A last job always runs: one line per job with its result and time, the totals, the checks across the shards, the verdict, and every log in one artefact (`sound-runs-all-logs`).

The scripts hold the work, not the YAML (`scripts/ci/SoundRuns.ps1`, `SoundRunsSummary.ps1`, the functions at the end of `Common.ps1`).

The trial, from the checkout:
- `gh workflow run sound-runs.yml --ref main -f ref=main -f configuration=Release`
- `--ref` picks the workflow file; `-f ref=` picks the tree the runs check (a branch, a tag or a commit).

## The jobs

The runner: 4 processors, 16 GB, 14 GB of disk, for a public repository free and without a minute limit; a job may run 6 hours, 20 jobs at once.
The expected times below take the local measures (WP18) at two to three times slower per processor; none is measured on the runner yet.

- Build: about 25 minutes (the whole Release build took 21 and 24 minutes in D459; this builds a little less, but the levelling tool compiles the shared sources once more). Limit 75 minutes.
- The engine's suite, whole: about 10 minutes (227 s here). Limit 30.
- The levelling tool, three shards of the bank, four jobs each, with the released library: about 15 minutes, of which a few for the library's download. Limit 45.
- The click run with the bank-wide guard, four shards of the bank: about 15 minutes each, the first a few more. Limit 60.
- Determinism, two shards of the bank: about 13 minutes each (601 s here for the whole). Limit 40.
- The app's suite without the click groups, determinism and the timing groups, four shards of its groups: about 15 minutes each. Limit 45.
- The timing groups, alone: about 5 minutes. Limit 20.
- Summary: a minute. Limit 15.

Each test program gets its own limit five minutes under its job's, so a run stopped at its limit is stopped by the script, with its log and the words "stopped at the limit", before GitHub stops the job.

The whole run: the build, a minute or two for the artefact, then the longest shard, then the summary; about 50 minutes, an hour at most if the runner is at its slow end.
- Runner time in all is about four to five hours, free on a public repository.
- The local runs took about 70 minutes with the machine doing nothing else.

## How the build reaches the test jobs

An artefact, `sound-runs-programs`, kept one day.
- It holds the three programs with their `.pdb` files (a crash prints names), the VST3 bundle and a manifest with the checkout's path, the commit and the configuration.
- Measured here: the Debug programs are 78 MB with 690 MB of `.pdb` files and a 30 MB VST3; the last Release test program here was 15 MB with a 136 MB `.pdb`. The Release artefact should be some 300 MB before zipping.
- A test job checks out the build's commit (not the input ref, which may have moved), downloads the artefact into its checkout, and refuses to run if the manifest's path, commit or configuration differ from its own.
- The paths baked in at configure time are why the path must match: the app's tests read `tests/data` through `COOLSYNTH_SOURCE_DIR`, "Hosted VST3" loads the VST3 from `COOLSYNTH_VST3_BUNDLE` in the build folder, and the engine's tests read their circuit references through `__FILE__`. GitHub's Windows runners all check out at `D:\a\CoolSynth\CoolSynth`.
- Only the engine's job checks out a submodule (the engine, for its references); nothing in the app's program reads a submodule at run time.

Not taken: each test job building its own small target.
- The app's test program alone is 337 objects plus JUCE; on a runner that is near the whole build's 20 minutes, fifteen times over, and the wall clock grows by that much.

Not taken: a build cache (actions/cache) between runs.
- The cache holds 10 GB per repository and drops entries unused for 7 days; the runs come at releases, often more than a week apart.
- MSBuild rebuilds what a fresh checkout's file times make look new, so a cached build folder saves little; a compiler cache (sccache) cannot cache the `/Zi` debug information the flags use (`CoolSynthFlags.cmake`) without moving to `/Z7`.

## How the runs are cut

Three new selectors, each a no-op when unset, so a local run without them does exactly what it did.
- `COOLSYNTH_SOUND_SHARD=k/n`: the factory sounds whose place in the bank is k-1 modulo n (`src/diagnostics/Shard.h`). The click groups and determinism take it.
- `--shard k/n` in the levelling tool: the same, for the tool.
- `COOLSYNTH_TEST_SHARD=k/n` in the app's test program: every n-th group of those chosen. `COOLSYNTH_TEST_ONLY` and `COOLSYNTH_TEST_SKIP` also take several parts split by `|`, and a part starting with `=` is a whole name (`=Panel` is the group "Panel", not every "Panel: ..." group).

The click run, four shards of the bank, each with `COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"`.
- The bank-wide guard judges each sound against its own written allowance; it needs no other sound's numbers, so each shard holds it for its own sounds. No separate guard job.
- The parts that play no factory sound by its place run whole in the first shard only: the four repeated keys, the knob moved at other block sizes, the tempo change, and the instrument read in the background, which pairs the bank's first sampled sounds with each other and would pair other sounds in a shard.
- The parts that sweep the bank (preset change, effect type change, Brightness and Space, the macros, the Time macro, the stolen voice, the guard) take their shard.

Determinism, two shards of the bank; its short arp test runs in both.

The levelling tool, three shards of the bank, `--threads 4`, with `COOLSYNTH_LIBRARY` at the released library.
- It needs the real recordings: the sampled sounds would measure silent with none and ask for nonsense levels.
- The job downloads the seven zips `installer/Instruments.iss` names from the Hugging Face dataset (about 1.4 GB), checks each against the SHA-256 written there, and unpacks them in the installer's order. This is the library players get, the v0.24.0 zips (organs still v0.3.0), not the user's local one.
- It fails when any sound needs a new level (the tool's own count of presets needing a non-trivial adjustment, more than 0.25 dB); the changes are listed in the summary and in each shard's CSV.

The app's suite, four shards of its groups, with `COOLSYNTH_TEST_SKIP` leaving out what has a run of its own.
- The click groups: the click run runs them with every sound, a superset of the suite's every third.
- Determinism and the timing groups.

## Failing loudly

Each run's checks, besides the program's exit code:
- A missing program, a manifest of another path or commit: nothing runs.
- The test program, with any selector set, lists the groups it chose and refuses to run when it chose none (exit code 4); the script also fails when no test started.
- The click, determinism and levelling runs print `sound shard k/n: S of P sounds`; no such line, or S of 0, fails.
- The click run fails if the bank-wide guard was not among its groups; the timing run fails if any of its six groups is not found by name.
- The summary fails when a shard wrote no result, when the shards of the bank do not add up to the whole bank, and when the groups chosen over all jobs are not every group of the test program.

## The timing-sensitive tests

Six groups hold a time on the clock and fail under load (TODO 45 and 56, D455's best of five medians):
- "Interface kit" (a knob 0.3 ms, a frame 5 ms), "Panel" (a knob's repaint 1.5 ms, a frame 7.5 ms), "Panel: the live parts", "Panel: the lid and the Matrix", "Panel: the rack, worked" (frames 7.5 ms, every card 30 ms), "Latency" (a key's place within 1 ms of the timer).
- They run in a job of their own, the only program on its runner, and a group that fails is run once more alone in a fresh program, as Surge XT's CI reruns its failed tests once. A pass on the retry is named in the summary.
- Still failing after the retry, the run fails.
- The runner is two to three times slower per processor than the user's computer, and these limits are absolute: the trial may show them failing on speed alone, not load. If it does, the choice is the user's: count them as advisory in this workflow, or have the tests read a time factor (`COOLSYNTH_TIMING_SCALE`, which the scripts already pass and no test reads yet, D454).

The click run's background read (an instrument read while a sound rings) runs in real time too; it stays in the first click shard, unretried.

## Release builds never ran the app's tests

`coolsynth::diag::failuresAreOffTheScreen()` (`src/diagnostics/QuietFailures.h`) read the C runtime's report modes back. Without `_DEBUG`, `crtdbg.h` defines `_CrtSetReportMode` as a plain 0, so in a Release build the check failed and the test program refused to start ("The test program will not run").
- Nobody saw it: the release pipeline runs no tests since D457, and the last Release test program here dates from 2026-11-20, before QuietFailures.
- The repair reads the modes back only with `_DEBUG`; the error-mode check stays. A Release build has no report dialog to quiet.
- Nothing else there depends on the user's machine: the error mode, the abort behaviour, the invalid-parameter handler and the crash handler are set by the program itself and work the same on a runner. The engine's test program has its own copy without the read-back, and the levelling tool calls only the setting part.

## Not checkable without a run

- That the four changed test files, the levelling tool and the new header compile: none of it is compiled here. The lead has it built.
- Every time above, and how even the round-robin cut of the app's groups is: the test program now prints each group's seconds when a selector is set (`group seconds:` lines), to cut the shards again from the trial's own numbers.
- Whether the Release build passes what the optimised Debug build passed: the guard's allowances (3 dB, one point of the low band) were measured on Debug; Release is `/Ox` with no JUCE assertions.
- Whether the timing groups meet their limits on the runner at all.
- "Panel: menus" and "Panel: the hint words" failed only inside 0.9.4's full local suite and passed alone (D478, TODO 62): an earlier group leaves state behind. A shard runs other groups before them, so the trial may pass or fail them differently from the local run; the shard's chosen list shows which groups ran first.
- How fast the runner downloads 1.4 GB from Hugging Face, and whether the sample memory (half the free memory, locked in RAM) behaves on a runner.
- Whether the engine's beat sync tests find a loopback gateway on the runner (they skip themselves when none opens; the 0.8.0 pipeline ran them there).
- The artefact's real size and its upload and download times.
- Whether artefact storage of a public repository counts against the 500 MB of the free plan: GitHub's pages say the runners are free for public repositories and do not say it for storage. The programs are kept one day, the logs 14, the gathered logs 30.

## The release procedure, for GEMINI.md

This text is in `GEMINI.md`'s "Project rules", in place of the old release bullet and the click detector bullet.

- Checks come in three sizes:
  - Locally, always: the sound or generator a change touched, with the cheap checks, seconds each: its render (`CoolSynthRender --preset <name>`), `COOLSYNTH_TEST_ONLY="Click detector" COOLSYNTH_CLICK_ONLY=<name>`, the levelling tool's `--only <name>`, `COOLSYNTH_TEST_ONLY=Determinism COOLSYNTH_PRESET_ONLY=<name>`.
  - Locally, when a change is broad: the set it can reach, minutes. Every sound that uses a changed generator; every sound after a change in the loading path or in shared DSP. The builder decides the set from what the change can reach and says in its report which set it ran and why.
  - On GitHub: the whole bank's full runs, "Sound runs" (`.github/workflows/sound-runs.yml`, WP20), once, on the final tree, before a sound release's tag.
- A release: set the version in `CMakeLists.txt` (`project(CoolSynth VERSION ...)`; Preferences shows it), write `docs/releases/v<version>.md` (one line per paragraph and per bullet: the release page shows every line break), then push the tag `v<version>`. `.github/workflows/release.yml` only builds, packages and publishes; it runs no tests (D457). Windows only while D376 holds.
  - A release that changes sound needs a green "Sound runs" on the commit to be tagged: started by hand once the tree is final, one run after the last change, `gh workflow run sound-runs.yml --ref main -f ref=main`. About an hour. Its summary says the whole bank and every group ran.
  - A UI release needs none (D473).
- The full runs on this computer stay a fallback, when GitHub cannot run them or the user asks for it: the app's suite with `COOLSYNTH_TEST_SKIP="bank-wide guard"`, the click run over every sound with `COOLSYNTH_CLICK_ALL=1 COOLSYNTH_TEST_ONLY="Click detector"` (it holds the bank-wide guard, D441), the engine's suite, and the levelling tool over the bank; about 70 minutes with the machine doing nothing else.

## Sources

- GitHub's limits (6 hours a job, 20 concurrent jobs, 256 jobs a matrix, 10 GB of cache, 500 MB of artefact storage on the free plan): https://docs.github.com/en/actions/reference/limits
- The standard Windows runner, 4 processors, 16 GB, 14 GB SSD: https://docs.github.com/en/actions/reference/runners/github-hosted-runners
- Free runners for public repositories; storage not stated: https://docs.github.com/en/billing/concepts/product-billing/github-actions
- upload-artifact (v7, retention 1 to 90 days, unique names in a matrix, the paths' common root, compression): https://github.com/actions/upload-artifact and https://github.com/actions/upload-artifact/releases (the repository pins v7.0.1; v7.0.2 is the newest)
- download-artifact (v8, `pattern` and `merge-multiple`): https://github.com/actions/download-artifact (the repository pins v8.0.1)
- Artefacts v4 about ten times faster than v3, at most 500 artefacts a job: https://github.blog/news-insights/product-news/get-started-with-v4-of-github-actions-artifacts/
- The cache, 10 GB a repository, entries unused for 7 days removed: https://docs.github.com/en/actions/reference/workflows-and-actions/dependency-caching
- Job summaries, 1 MiB a step, 20 shown a job: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-commands
- `workflow_dispatch` inputs, `needs` with `always()`: https://docs.github.com/en/actions/reference/workflows-and-actions/workflow-syntax
- `timeout-minutes` and `name` may use the matrix: https://docs.github.com/en/actions/reference/workflows-and-actions/contexts
- `fail-fast` and `continue-on-error` in a matrix: https://docs.github.com/en/actions/how-tos/write-workflows/choose-what-workflows-do/run-job-variations
- The jobs of a run attempt, with their times, for the summary: https://docs.github.com/en/rest/actions/workflow-jobs
- The Windows runner's workspace on D:, C: slower: https://github.com/actions/runner-images/issues/8755
- sccache needs `/Z7`, not `/Zi`: https://github.com/mozilla/sccache/blob/main/README.md
- Surge XT's CI: a matrix of builds, tests by `ctest -j 4` with one `--rerun-failed`, no artefacts between jobs and no test sharding: https://github.com/surge-synthesizer/surge/blob/main/.github/workflows/build-pr.yml
- JUCE's own workflow hands its builds and tests to a private repository (JUCE-utils), so it shows nothing to copy: https://github.com/juce-framework/JUCE/blob/master/.github/workflows/juce_private_build.yml
- `_CrtSetReportMode` without `_DEBUG`: the Windows SDK's `crtdbg.h` (10.0.26100.0, line 603 here).
