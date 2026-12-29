# Designing for CoolSynth's screen

CoolSynth's screen is a web page, `src/screen/page-play/`, the same in the app, the VST3, the CLAP and the Audio Unit.
The designer works on that real page: a sketch for anything new in layout, a mock-up for a change of look.
Both are files in a folder of his own, handed in as a pull request; nothing needs a compiler.

If you are an AI agent helping the designer: this file is your entry point. Read it whole, then the files it names.
The designer starts you with one sentence: "Read docs/design/prototyping/README.md of the repository tomcoolpxl/CoolSynth on GitHub and follow it."

What changed on 29 December 2026: the kit's panel pages, canvas exports and look files are gone from the flow. A hand-over is a sketch or a mock-up over the real page, as below.

## Setting up, once

You, the agent, set this up yourself, once per computer; work out the commands for the machine you are on.

- Needed: git, the GitHub command line tool (gh), Python 3, and Chrome or Edge.
- Log in with gh auth login, the browser way: show the designer the code and the address, and he confirms in his own browser. Never handle his password or a token.
- Clone the repository: git clone https://github.com/tomcoolpxl/CoolSynth.git
  - No submodules, no build tools and nothing of the app are needed.
- An agent in Claude's cloud pushes through the Claude GitHub App (D631) and cannot serve a page; the pictures from the check are its way of seeing the result.

## Sketch or mock-up

- A sketch answers where things go and how large: labelled blocks at true size in the window's frame. Use one for anything new in layout.
  - How to write one is in [sketches/README.md](sketches/README.md); [sketches/example.html](sketches/example.html) has every kind of block.
- A mock-up answers how it looks: his CSS laid over the real page, everything he did not touch shown as built. Use one for a change of look, or for a layout whose sketch the owner picked.
- Each is its own pull request. A layout comes as a sketch first; its mock-up follows once the sketch is picked.
- No canvas, board export, zip or font file comes in.

## His folder

One folder per hand-over: `docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/`, for example `prototypes/2026-12-30-round-tiles/`.
The name is a date and a short name in letters, digits and hyphens; the page loads no other.
Copy [prototypes/2026-12-29-example/](prototypes/2026-12-29-example/) to start.

- `mock.css`, his look. The page loads it after its own styles, so his rules win where they are as specific as the page's.
  - Change the page's tokens (`--cs-...`, `--knob-...`) where one fits; a size the tokens give is taken by its name.
  - Aim each rule at the one part it changes, by the page's own ids, classes and parts (`#synthView cs-modchips`).
- `mock.js`, optional and small: clicks or states the page lacks, for the mock-up only. It runs once the page is up.
- Sketch files, `.html`, optional: the sketches of this hand-over. Their paths are from the checkout's root.
- `views.txt`, optional: the views the check shoots, one per line (`play`, `synth`, `matrix`); without it, Play and Synth.
- `README.md` or other notes in `.md`, and pictures in `.png`, optional.

The page is the real one on the made-up synth (`src/screen/shared/link-fake.js`): every setting, the sounds and the views work without the app.
Inside the app the folder is never loaded.

## The check

The pull request's check, "prototype check", runs within a few minutes and lists every problem with its file and line.
It runs main's copy of `tools/prototype_check.py`, so a pull request cannot loosen its own check.

It refuses:

- A change to any file outside his one folder, a deleted file, a link, or a change to the example folder.
- A folder name other than `<yyyy-mm-dd>-<short-name>`.
- Files other than `mock.css`, `mock.js`, `views.txt` in the folder itself, and `.html`, `.md`, `.png`; more than 60 files, a file over 3 MB, more than 15 MB in all.
- A folder with nothing to show: no `mock.css`, no `mock.js` and no sketch.
- An outside address in `.html`, `.css` or `.js`: http:, https:, ws:, wss:, ftp:, file:, mailto:, a //host address, a data: address that can carry script.
  - Notes in `.md` may hold addresses.
- A path that leaves his folder: `../` out of it, a path from `/`, a drive letter, javascript: or another scheme.
- Network calls and text run as code: fetch(, XMLHttpRequest, WebSocket, EventSource, sendBeacon, import(, type="module", eval(, new Function, setTimeout or setInterval with a string.
- Kept or sent data: localStorage, sessionStorage, indexedDB, document.cookie, window.open, serviceWorker, Worker(, postMessage.
- The elements iframe, object, embed, a form with an action, base, a meta refresh, a link whose rel is not stylesheet or icon.
- A font: @font-face or a data: font.
- A view in `views.txt` the page does not have; a setting, part or cs- element the facts and the kit do not have.

For a folder that passes it lists each file with script and its number of lines, for the lead to read.
It then shoots the real page with his folder in a headless Chrome on GitHub's runner, 1280 by 985, in Ice: each view of `views.txt`, and each sketch in its frame.
The pictures are the run's artifact, "prototype-pictures", on the check's page under Summary.

Run the same check on your clone before pushing: python tools/prototype_check.py --folder docs/design/prototyping/prototypes/<folder> --shoot <some folder>

## Handing it in

- A branch named prototype/<short-name> from main.
- Commits of that folder only: git add docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>, then git commit.
- A push of the branch, then the pull request: gh pr create --base main --title "..." --body-file <file>.
  - Its text says what the hand-over shows, which part it is for, and what is still open.
- To change it later: commit to the same branch and push; the pull request and its check follow.
- It touches nothing outside `docs/`, so it starts no Windows build.

## What the lead does

The lead is the owner's AI. It handles every pull request; the owner never approves or merges on GitHub.

- It runs main's copy of the check on the branch and reads every script the check lists.
- It merges a pull request that passes and changes only its own folder.
- It opens the folder in the real page and the compare page on a local server.
- It notes the pull request, the evidence and the open decisions in [STATUS.md](STATUS.md).

## The gate

- Approval is the owner's alone, by a pick list on the mock-up page, in a session with the lead.
- The pick is noted in STATUS.md with the pull request and the commit it was made against.
- A merge is not a decision: a merged folder is a proposal until the owner picks it.
- A mock-up decides only its own part; whatever else it shows is the page as built.
- Nothing is built from a hand-over until the owner names it for a release.

## His look

- After the owner's pick, the lead carries his look into `src/screen/shared/designer.css` by hand, with the part and the date.
- designer.css holds his values only; the old C++ panel's look is in `panel-look.css` beside it.
- His folder then is history: it stays as he handed it in and is never loaded by the app.

## Seeing the result

Serve a folder with Python's own server and open the page in Chrome or Edge at 100 % zoom.

From the folder that holds the checkout (its parent), with python -m http.server 47650 there:

```
http://localhost:47650/CoolSynth/src/screen/page-play/index.html?mock=2026-12-29-example&view=synth
http://localhost:47650/CoolSynth/src/screen/page-play/compare.html?mock=2026-12-29-example&view=synth
```

From the checkout itself, with python -m http.server 47650 there:

```
http://localhost:47650/src/screen/page-play/index.html?mock=2026-12-29-example&view=synth
http://localhost:47650/src/screen/page-play/compare.html?mock=2026-12-29-example&view=synth
```

- `mock=<folder>` lays his folder over the page; `view=play`, `view=synth` or `view=matrix` picks the view; `theme=fresh` shows Fresh.
- The compare page shows the page as built beside the page with his folder; `layout=tabs` shows them one at a time.
- A sketch: `index.html?sketch=docs/design/prototyping/prototypes/<folder>/<file>.html`, with `&mock=<folder>` to see it with his look.
- Several sketches side by side: `compare.html?sketch=<path>&sketch=<path>`.
- More start words of the made-up synth (`sound=<n>`, `arp=on`) are in docs/design/screen.md, "Options and the compare page".

## History, not to build from

- kit/panel.html and the folders under prototypes/ from before 29 December 2026 (_template, 2026-12-13-simplified-layout, 2026-12-20-designer-notes, 2026-12-21-designer-answers) draw the deleted C++ panel. They stay as history.
- kit/ and facts/ remain as the source of the page's kit (`src/screen/shared/kit/` is its copy) and of the facts the check reads; [facts/FACTS.md](facts/FACTS.md) lists every setting id and module type.
- docs/interface-v3.md, deleted for 1.0 and in git's history, describes how the C++ panel behaved.
