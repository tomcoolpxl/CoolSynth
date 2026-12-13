# Prototyping CoolSynth's panel

This folder is for drawing new designs of CoolSynth's panel as web pages, at the panel's true size, with the engine's real settings.
A prototype is one whole design, its look included, handed over as a folder of pages in a pull request.
Nothing here needs a compiler or a server: a page opens by a double-click on its .html file.

If you are an AI agent helping the designer: this file is your entry point. Read it whole, then the files it names under "Read next".
The designer starts you with one sentence: "Read docs/design/prototyping/README.md of the repository tomcoolpxl/CoolSynth on GitHub and follow it."

## Setting up, once

You, the agent, do this setup yourself, once per computer.
Check first and install only what is missing: git and Python are usually there already.
Ask the designer only for the few things marked "the designer".

- Check what is there: git --version, gh --version, python --version (python3 --version on a Mac), and that Chrome or Edge is installed.
- Install what is missing.
  - On Windows, with winget:
    - winget install -e --id GitHub.cli --accept-package-agreements --accept-source-agreements
    - the same line with Git.Git for git, and with Python.Python.3.12 for Python
    - A program installed this way is found only in a new terminal session: start one before going on.
  - On a Mac, with Homebrew: brew install gh, and brew install git python if they are missing.
    - Without Homebrew, the designer installs it once from brew.sh; it asks for his password.
  - On Linux: the distribution's packages git, gh and python3.
  - Chrome or Edge is for the screenshot command. Windows has Edge; on a Mac without either, the designer installs Chrome.
- Log in to GitHub, once: gh auth login --hostname github.com --git-protocol https --web
  - The command prints a one-time code and the address https://github.com/login/device, and then waits.
  - Show the designer the code and the address in plain words.
  - The designer opens that address in his own browser, signs in to GitHub, types the code and confirms.
  - The command ends by itself once he has confirmed. That can take minutes: give it a long timeout, or run it in the background and read its output. If it waits for Enter, send an empty line.
  - Never ask the designer for his password or a token, and never type either yourself.
  - Then run gh auth setup-git, and check with gh auth status.
- Accept the invitation to the repository, after the designer says yes.
  - gh api user/repository_invitations lists the open invitations; take the id of the one for tomcoolpxl/CoolSynth.
  - gh api -X PATCH user/repository_invitations/<id> accepts it.
  - No invitation and no access: the designer asks the owner for one.
  - Check: gh api repos/tomcoolpxl/CoolSynth --jq .permissions.push must print true.
- Tell git who commits, only if it is not set yet (git config --global user.name prints nothing).
  - Ask the designer which name to show: git config --global user.name "<name>"
  - GitHub's no-reply address keeps his own address private: git config --global user.email "<id>+<login>@users.noreply.github.com", with id and login from gh api user.
- Tell the designer what you installed and that the setup is done.

From here on you do everything yourself: clone, branch, commit, push, pull request.

## Getting the kit

- Clone the repository with git: git clone https://github.com/tomcoolpxl/CoolSynth.git
  - No submodules, no build tools and nothing of the app are needed; a plain clone leaves the submodules out.
- Work in a new folder docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/, copied from prototypes/_template.

## The synth in short

CoolSynth is a two-layer software synth (a standalone app, a VST3 and a CLAP plugin), version 0.12.2 in these facts.

- Two layers, A and B, each a full synth voice; the sound mixes them.
  - Between them: a play mode (Poly, Mono, Legato, Unison, Kit, per layer), Balance, Detune and Spread.
- Per layer, 3 sources, in slots G1 to G3.
  - 15 source types: VA, Noise, FM2, FM4, Wavetable, String, Modal, Sample, Grain, Chip, Kick, TB-303, 808 Drums, 808 Metal, 808 Snare & Clap.
  - Every source has Level, Pan, Octave, Semitone, Fine, Key Track, On, and a Combine mode (Sync, Ring, FM, AM, Live) with its Amount.
- Per layer, 3 filters or shapers, in slots P1 to P3: Ladder, SVF, Crusher, Folder, Saturator, Formant, Comb.
- Per layer, 6 effects, in slots I1 to I6, of 14 types: Distortion, LoFi, Phaser, Flanger, Chorus, Delay, Reverb, Compressor, EQ, Pump, Grain, Room, Pitch, Stutter.
- 6 master effects after the layers are mixed, slots F1 to F6, of the same 14 types.
- Every slot can be Off; a slot's knobs follow its type (facts/modules.json lists each type's knobs and the ones its card shows).
- Modulators, per layer: 3 envelopes (the first is the amp envelope), 2 LFOs per voice, 2 layer LFOs, a layer envelope, a 16-step sequencer and a chaos source.
- The modulation matrix: 24 rows per layer (source, destination, amount, via, curve) and 8 routes to the effects; 30 sources, Off included.
- 8 macros for the whole sound.
- The Pinned strip: 8 knobs shown with the lid closed; each is a macro, one pinned setting, or for 5 to 8 a default (Glide, Brightness, Space, Volume).
- The arpeggiator: one for the sound, or a layer's own (Own arp): rate 1/4 to 1/32, 11 patterns, 1 to 3 octaves, gate, swing, chance, ratchets, accents, a Euclidean rhythm, latch.
- The chord: one for the sound or a layer's own, 13 chord types besides Off, strum, and up to 5 learned notes.
- Master: Brightness, Space, the faders Layer A, Layer B, FX send and Volume, and a Master Boost.
- 1264 settings in all, each with an id, a range, a unit and a default.
- Two looks: Ice (light, the default) and Fresh (dark).
- The panel is 1280 pixels wide: 539 high with the lid closed, 869 with the lid open.
  - The lid closed shows the sounds, the arp, the chord and the Pinned strip above the keys; the lid open shows a layer's lanes of cards, or the Matrix.

## Read next

- [kit/README.md](kit/README.md): the kit, every cs- element and its attributes, states and clicks, looks. Read all of it before drawing.
- [facts/FACTS.md](facts/FACTS.md): every setting id, every module type and its knobs, the fonts, the panel's named parts. The same facts as JSON are in facts/.
- [kit/panel.html](kit/panel.html): the current panel drawn with the kit. Start from it.
- The real app, in three pictures at the top of the repository:
  - screenshot.png, the lid closed in Ice
  - screenshot-lid.png, the lid open on layer A in Ice
  - screenshot-fresh.png, the lid open in Fresh
  - They are 2560 wide, twice the panel's size; a prototype is drawn at 1280.
- [docs/interface-v3.md](../../interface-v3.md): how the panel behaves, for depth.

## Making a prototype

- Copy prototypes/_template to prototypes/<yyyy-mm-dd>-<short-name>/, for example prototypes/2026-12-20-wide-filters/.
- Build its pages with the kit's cs- elements, as kit/README.md describes; plain HTML only where a design needs something the kit lacks.
- Every control names what it is:
  - setting="pA.lfo1.rate" for one of the engine's settings, an id from facts/settings.json
  - new="Drift: a slow random pitch wander per voice" for a control the engine does not have, at least 8 characters saying what it does
  - part="tab.matrix" for something of the current panel that is not a setting, a name from facts/parts.json
- The look is a look.js beside the pages (the template's is a copy of Ice); a light and a dark look are two files of one design.
- Images, fonts and patterns go beside the pages, at their native size: one image pixel is one panel pixel.
- Draw at true size, 1280 wide, and view at 100 % browser zoom. The kit never scales.
- States and clicks are attributes (when=, toggles=, sets=, shows=): a page needs no script of its own besides its look.
- Before handing over, open each page with ?describe=1 added to its address, or run CS.describe() in the browser's console.
  - It must list no unbound control and no problem, and the page must show no box of problems under the panel.

## What a page must not do

The check (tools/prototype_check.py) refuses these. It reads text only, comments included.

- Load anything from outside: no http:, https:, ws:, wss:, ftp:, mailto: or file: address and no //host address in any .html, .js, .css, .svg or .json.
  - The SVG namespace names (xmlns="http://www.w3.org/2000/svg" and the like) are allowed as names.
  - Notes in .md and .txt files may hold addresses.
- Use a data: address that can carry script (HTML, XML, SVG, JavaScript). A data: PNG or font is fine.
- Name a file outside its own folder, ../../kit/ and ../../facts/: no other ../ path, no path starting with /, no drive letter, no javascript: or other scheme.
- Run code beyond its states: no fetch(, XMLHttpRequest, WebSocket, EventSource, sendBeacon, import( or type="module", eval(, new Function, setTimeout or setInterval with a string.
- Keep or send anything: no localStorage, sessionStorage, indexedDB, document.cookie, window.open, serviceWorker, Worker(, postMessage.
- Use the elements iframe, object, embed, a form with an action, base, a meta refresh, or a link whose rel is not stylesheet or icon.
- Put script in an SVG: no script element, no on...= handler, no foreignObject.
- Name a setting, part or cs- element the facts and the kit do not have.
- Hold other files than .html .js .css .md .png .jpg .jpeg .svg .json .txt, links, more than 60 files, a file over 3 MB, or more than 15 MB in all.

## Screenshots

- python docs/design/prototyping/kit/shot.py <page.html or prototype folder> writes a PNG per page next to the page; --look NAME, --state NAME, --scale 2 and --out DIR change what it shoots and where.
- It is how an agent looks at its own pages, with no clicking.
- Pictures may be committed with the folder, but need not be.
- The details are in kit/README.md, under "Screenshots".

## Bringing it in

The folder holds:

- index.html, the first board, and any further pages
- look.js, and any further look files
- the images and fonts the look uses

It comes in as a pull request to main that adds one new folder and changes nothing else:

- A branch named prototype/<short-name> from main.
- Commits of that folder only: git add docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>, then git commit.
- A push of the branch: git push -u origin prototype/<short-name>.
- The pull request, with the GitHub command line: gh pr create --base main --title "..." --body-file <file>.
  - Its text says what the prototype is, which facts version it was made against, and what is still open.
- To change it later: commit to the same branch and push; the pull request follows.

## What happens then

- The check named "prototype check" runs on the pull request within a minute or two and lists every problem with its file and line.
  - Correct them on the same branch; the check runs again.
- The lead (the owner's AI) handles the pull request: it runs the same check, merges a pull request that passes and changes only its own folder, and opens the pages on a local server that serves only this folder.
- It notes the pull request's status, the evidence and the open decisions in STATUS.md beside this file, and puts the decisions to the owner as pick lists. The answers are noted there too.
- The owner decides what is built, and when: a prototype is a proposal, not an order. Nothing of it goes into the app until the owner names it for a release.

## Keeping up with the facts

- The facts are generated from the app's code at every change of the engine or the panel, and committed with it.
- Say in the pull request's text which facts version the prototype was made against (the version line of facts/FACTS.md).
- After an update of the kit or the facts, open each page again, run CS.describe() and correct what it reports: a renamed setting, a new part name, a knob that moved.
