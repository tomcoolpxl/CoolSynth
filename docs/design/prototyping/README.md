# Prototyping CoolSynth's panel

This folder is for drawing new designs of CoolSynth's panel as web pages, at the panel's true size, with the engine's real settings.
A prototype is one whole design, its look included, handed over as a folder of pages in a pull request.
Nothing here needs a compiler or a server: a page opens by a double-click on its .html file.

If you are an AI agent helping the designer: this file is your entry point. Read it whole, then the files it names under "Read next".
The designer starts you with one sentence: "Read docs/design/prototyping/README.md of the repository tomcoolpxl/CoolSynth on GitHub and follow it."

## Setting up, once

You, the agent, set this up yourself, once per computer; work out the commands for the machine you are on.

- Needed: git, the GitHub command line tool (gh), Python, and Chrome or Edge. Install what is missing.
- Log in with gh auth login, the browser way: show the designer the code and the address, and he confirms in his own browser. Never handle his password or a token.
- Accept the invitation to tomcoolpxl/CoolSynth after his yes, and check that you may push.
- Make sure git has a name and an e-mail address for commits.

From here on you do everything yourself: clone, branch, commit, push, pull request.

## Getting the kit

- Clone the repository with git: git clone https://github.com/tomcoolpxl/CoolSynth.git
  - No submodules, no build tools and nothing of the app are needed; a plain clone leaves the submodules out.
- Work in a new folder docs/design/prototyping/prototypes/<yyyy-mm-dd>-<short-name>/, copied from prototypes/_template.

## The synth in short

CoolSynth is a two-layer software synth (a standalone app, a VST3 and a CLAP plugin), version 0.25.1 in these facts.

- Two layers, A and B, each a full synth voice; the sound mixes them.
  - Between them: a play mode (Poly, Mono, Legato, Unison, per layer), Balance, Detune and Spread.
- Per layer, 3 sources, in slots G1 to G3.
  - 10 source types: VA, Noise, FM2, FM4, Wavetable, String, Modal, Sample, Grain, Chip.
  - Every source has Level, Pan, Octave, Semitone, Fine, Key Track, On, and a Combine mode (Sync, Ring, FM, AM, Live) with its Amount.
- Per layer, 3 filters or shapers, in slots P1 to P3: Ladder, SVF, Crusher, Folder, Saturator, Formant, Comb, Diode.
- Per layer, 6 effects, in slots I1 to I6, of 14 types: Distortion, LoFi, Phaser, Flanger, Chorus, Delay, Reverb, Compressor, EQ, Pump, Grain, Room, Pitch, Stutter.
- 6 master effects after the layers are mixed, slots F1 to F6, of the same 14 types.
- Every slot can be Off; a slot's knobs follow its type (facts/modules.json lists each type's knobs and the ones its card shows).
- Modulators, per layer: 3 envelopes (the first is the amp envelope), 2 LFOs per voice, 2 layer LFOs, a layer envelope, a 16-step sequencer and a chaos source.
- The modulation matrix: 24 rows per layer (source, destination, amount, via, curve) and 8 routes to the effects; 30 sources, Off included.
- 8 macros for the whole sound.
- The Pinned row: 8 knobs for the whole sound; each is a macro, one pinned setting, or free.
- The arpeggiator: one for the sound, with an Arp switch per layer: Div 1 to 1/32 with triplets and dotted, 11 patterns, Oct 1 to 3, gate, swing, chance, Offset, Hold, and Euclid with a trigger loop and a note loop.
  - The Arp button in the top bar, right of Undo and Redo, switches it on and off; its lamp lights while the arp is on.
- The chord: one for the sound, 12 chord types and Custom 1 to 3 besides Off, strum, and up to 5 learned notes in each custom chord, with Learn.
- Master: Brightness, Space, the faders Layer A, Layer B, FX send and Volume, and a Master Boost.
- 1290 settings in all, each with an id, a range, a unit and a default.
- Two looks: Ice (light, the default) and Fresh (dark).

The panel, from the top:

- The top bar, 48 high: the title, the tempo, Undo and Redo, the Arp button; voices and CPU, Panic and the gear for Preferences at the right.
- The top card: the chain, the scope with its padlock and the four faders, with six sliders under them (Balance, Detune, Spread, Glide, Brightness, Space).
  - The chain draws each layer as a row of chips, the sources first, then filters, Amp and effects, a chevron between two chips.
  - Between two sources a plus sign when they are mixed, or the designer's pink flag lettered with the link (FM, Sync, Ring, AM, Live); a click on it opens the editor at that pair.
  - The master effects come after a bracket that joins both rows, in columns of two; one alone sits between the rows.
  - With many modules the chips narrow alike, all one width, and their names shorten down to three letters; an empty layer shows a dashed box "+ Add a source to start Layer B".
- The bar: the tabs Layer A, Layer B, Matrix and Copy to B; the sound's name between its arrows, Save and Revert; the view switch.
- The view switch: four buttons, Controls, Play, Editor and Keys, each on or off by itself.
  - Controls shows the Pinned row, Play the Arp, Chord and Voices lanes, the Editor a layer's rows of cards (or the Matrix), Keys the keys.
  - The pitch and mod wheels sit left of the keys.
- The hint line, then the keys.

The panel is 1280 pixels wide, and its height follows the views shown:

- 994 with Controls, Editor and Keys, as the app first opens.
- 1208 with all four, 685 with Controls, Play and Keys, 471 with Controls and Keys, 323 with none.
- Controls adds 86, Play 214, the Editor 523 and the keys 62.
- The face sits 10 in from the window's sides; the top card, the bar and the pinned row run from 20 to 1260.
- The keys are the designer's since 0.25.1: 48 white keys 24 wide, from C1 to A7, and kit/panel.html draws the same.
- The window can be made smaller, down to half this size; the panel is the same, scaled.

## Read next

- [kit/README.md](kit/README.md): the kit, every cs- element and its attributes, states and clicks, looks. Read all of it before drawing.
- [facts/FACTS.md](facts/FACTS.md): every setting id, every module type and its knobs, the fonts. The same facts as JSON are in facts/; parts.json and looks.json there are the deleted C++ panel's, no longer written (TODO.md).
- [kit/panel.html](kit/panel.html): the current panel drawn with the kit. Start from it.
- [sketches/README.md](sketches/README.md): sketching a new direction in labelled blocks at true size, in the real page's frame, before it is drawn.
- The real app is a web page since 0.36.0, `src/screen/page-play/` (`docs/design/screen.md`); open it in a browser from a local server to see it on the made-up synth.
- The old C++ panel, in three pictures at the top of the repository, until they are shot again from the page:
  - screenshot.png, Controls, Editor and Keys on layer A in Ice, as the app first opens
  - screenshot-lid.png, Controls, Play and Keys in Ice, the Editor off
  - screenshot-fresh.png, as the first, in Fresh
  - They are 2560 wide, twice the panel's size; a prototype is drawn at 1280.
- kit/panel.html keeps the designer's own sizes where the designer drew them, so it can differ from the app by a few pixels; the parts the designer did not draw (the Play lanes, the wheels, a crowded or empty chain) follow the app.
- [docs/interface-v3.md](../../interface-v3.md): how the deleted C++ panel behaved, kept as history.

## Making a prototype

- Copy prototypes/_template to prototypes/<yyyy-mm-dd>-<short-name>/, for example prototypes/2026-12-20-wide-filters/.
- Build its pages with the kit's cs- elements, as kit/README.md describes; plain HTML only where a design needs something the kit lacks.
- Every control names what it is:
  - setting="pA.lfo1.rate" for one of the engine's settings, an id from facts/settings.json
  - new="Drift: a slow random pitch wander per voice" for a control the engine does not have, at least 8 characters saying what it does
  - part="tab.matrix" for something of the current panel that is not a setting, a name from facts/parts.json
- The look is a look file beside the pages (the template's look.js is a copy of Ice); a light and a dark look are two files of one design, for example look-light.js and look-dark.js.
- Images and patterns go beside the pages, at their native size: one image pixel is one panel pixel.
- Fonts: the kit carries the app's fonts and also Inter and JetBrains Mono; a look names the ones it uses. Another font goes beside the pages with its licence text.
- Draw at true size, 1280 wide, and view at 100 % browser zoom. The kit never scales.
- States and clicks are attributes first (when=, toggles=, sets=, shows=).
- Where the kit lacks a behaviour, a page may carry a small script of its own, inline or as a .js file in its folder; kit/README.md names the kit's functions it may call.
  - A script may not reach the network or run text as code (see "What a page must not do"); the owner's AI reads every script.
- Before handing over, open each page with ?describe=1 added to its address, or run CS.describe() in the browser's console.
  - It must list no unbound control and no problem, and the page must show no box of problems under the panel.

## What a page must not do

The check (tools/prototype_check.py) refuses these, in pages and in script files alike. It reads text only, comments included.
For a folder that passes, it lists each file with script of its own and its number of script lines, for the lead to read.

- Load anything from outside: no http:, https:, ws:, wss:, ftp:, mailto: or file: address and no //host address in any .html, .js, .css, .svg or .json.
  - The SVG namespace names (xmlns="http://www.w3.org/2000/svg" and the like) are allowed as names.
  - Notes in .md and .txt files may hold addresses.
- Use a data: address that can carry script (HTML, XML, SVG, JavaScript). A data: PNG or font is fine.
- Name a file outside its own folder, ../../kit/ and ../../facts/: no other ../ path, no path starting with /, no drive letter, no javascript: or other scheme. A script file loads by a relative path, as look.js does.
- Reach the network or run text as code: no fetch(, XMLHttpRequest, WebSocket, EventSource, sendBeacon, import( or type="module", eval(, new Function, setTimeout or setInterval with a string.
- Keep or send anything: no localStorage, sessionStorage, indexedDB, document.cookie, window.open, serviceWorker, Worker(, postMessage.
- Use the elements iframe, object, embed, a form with an action, base, a meta refresh, or a link whose rel is not stylesheet or icon.
- Put script in an SVG: no script element, no on...= handler, no foreignObject.
- Name a setting, part or cs- element the facts and the kit do not have.
- Hold other files than .html .js .css .md .png .jpg .jpeg .svg .json .txt, links, more than 60 files, a file over 3 MB, or more than 15 MB in all.

## Screenshots

- python docs/design/prototyping/kit/shot.py <page.html or prototype folder> writes a PNG per page next to the page; --look NAME, --state play=on (any state of the page, repeatable)
, --scale 2 and --out DIR change what it shoots and where.
- It is how an agent looks at its own pages, with no clicking.
- Pictures may be committed with the folder, but need not be.
- The details are in kit/README.md, under "Screenshots".

## Bringing it in

The folder holds:

- index.html, the first board, and any further pages
- its look file or files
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
- STATUS.md also lists, per design, what the app has, what is planned and not built, and what still has to be drawn. Read it before you start and tell the designer what it says.
- The project's to-do list is TODO.md at the top of the repository. Its item 67 is the same list for this design: planned, not built. Read it too; it is the owner's list, so do not change it.

## Keeping up with the facts

- The facts are generated from the app's code at every change of the engine or the panel, and committed with it.
- Say in the pull request's text which facts version the prototype was made against (the version line of facts/FACTS.md).
- After an update of the kit or the facts, open each page again, run CS.describe() and correct what it reports: a renamed setting, a new part name, a knob that moved.
