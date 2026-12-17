# Prototyping status

What came in by pull request, what was done with it, and what waits for the owner.

The lead (the owner's AI) writes this file; a prototype's pull request does not change it.

Each pull request gets an entry: where it came from, the check's result, how it was handled, the evidence, and the decisions it leaves open.

In a session the lead puts the open decisions to the owner as pick lists and notes the answers here.

## The order of work

The owner, 2026-12-13: "these questions should be asked before we build things, not when the price is already paid."

- First the questions: before anything is built, the lead puts every decision of that piece of work to the owner as pick lists, bundled, and notes the answers here.
- Then the build, exactly as answered.
- Then the pull request: the work comes in as one, and the lead handles it: check, merge, pages opened, pictures made with the kit's screenshot command.
- Then the note: status, evidence and whatever came up during the build, in this file.
- Then the owner: in a session the lead shows the result and puts what came up to the owner as pick lists.
- Last the app: nothing of a prototype goes into the app until the owner names it for a release.

What comes first when two things pull

- The owner's words come before the lead's reading of them.
- A question comes before the cost it decides.
- Running work is not cancelled because of a correction; it is steered.
- No dialog that asks the owner to allow or approve something; only pick lists about real decisions.

## Pull request 1: how a pull request is handled (2026-12-13)

- From the lead, branch `docs/pull-requests-only`.
- Content: "What happens then" in this folder's README.md, the Prototyping block in GEMINI.md, D559 in DECISIONS_LOG.md, and this file.
- Check: text only, nothing to run.
- Handled: merged by the lead on 2026-12-13.
- Evidence: the owner's words, quoted in D559.
- Open decisions for the owner
  - None.

## Trial run: the designer's layout rebuilt in the kit (merged, 2026-12-13)

- What it is: the designer's layout as it stood on 2026-12-13, rebuilt once with the kit so that he continues from it. It comes in as a pull request, as his own work will, to try the whole path.
- Status: pull request 2, merged by the lead on 2026-12-13 (be6fa7c). The folder is `prototypes/2026-12-13-simplified-layout/`. The kit changes it needed went onto `main` before it (37fceb7).
- Check: main's copy of the check on the branch, OK; the check on GitHub, its first real run, passed in 7 seconds.
- Evidence
  - `index.png` and `index-dark.png` in the folder, made with `kit/shot.py`.
  - The lead put the light picture beside the designer's: the same sections, cards, knobs and type.
  - The worker's measures against his pictures at twice the size: parts within about 1 pixel, text widths within half a pixel.
  - Opened from a server that serves only this folder: 397 controls described, none unbound, no problems, no console errors.
  - 131 controls are bound to settings; 21 are marked new.
- What the owner should know
  - Sources: his note, his two pictures, his two pattern images and an older text export of the light board. Of his canvas only the head of one file was read.
  - The 21 new controls, which his design has and the engine does not: Copy to B and Copy to A (tab row and per card), Hide pinned, empty Pinned slots 6 to 8, the envelope's Target switch (Cutoff, Pitch, Pitch 2), Layer LFO 1 under that name with its tile and its Matrix button, Wheel on the layer LFO, Chord on or off, and the page's own look switch.
  - Copied as drawn, though possibly an accident on his board: the faders' blue round handle.
  - The dark look of states his dark board does not show (lid closed, Matrix, menus) is the worker's guess.
  - The page is 978 pixels high; his board is 980.
  - Not tried: Firefox and Safari, and the hover hints against his.
- Decided by the owner before the build (2026-12-13)
  - The layout in both looks, light and dark; his small studies are not rebuilt.
  - His two fonts, Inter and JetBrains Mono, are added to the kit with their licence texts.
  - One page with two look files, not two pages.
- Open decisions for the owner
  - None.
- Decided by the owner after the result (2026-12-13)
  - The title stays the redrawn approximation in Archivo ExtraBold. His is set in TT Racing, a commercial font of TypeType that a public repository may not carry.
  - A prototype's pages may carry small scripts of their own, so that his agent can write the clicks the kit lacks (pick-to-pin and the pin dialog, Revert, Cancel, adding a card from the add menus, a chain chip leading to its card, the route count). The lead reads every page script before it opens a pull request's pages. Done in 9f3d634: the check lists every file with page script; the kit's README and the entry file say what a script may do. The check had in fact never refused a page's own script; only the documents said so.
  - Decided by the lead inside that: a page's script still may not reach the network or run text as code; the check keeps refusing those.

## The simplified layout in the app: what is in, what is planned (D560, 2026-12-13)

This list is for the designer as much as for the owner: it says what of the design the app has, and what is planned and not built yet.

- In the app with release 0.13.0 (built and tested 2026-12-13): the look only
  - Both colour sets: the design's light look replaces Ice, its dark look replaces Fresh.
  - Inter and JetBrains Mono, the slanted title, the grain texture, the white knob tops, the round fader handles.
  - Buttons, readouts, switches, tags, shadows, keys and menus in the design's style.
  - No control is added and the layout is as before. The wider lettering shifted one thing: the voices reading in the top bar sits 6 pixels further left; a few name buttons are 2 to 8 pixels wider with nothing beside them moving.
  - Where the design's files name no colour (menus, dialogs, the side tabs, some of the dark look's edges, the warning colours), the builder derived one from the design's own greys.
  - Two of the design's colour pairs are below the contrast rules: the idle lane grey on the light lane (1.4 to 1) and the dark look's "off" text on its card (3.3 to 1). Kept as designed; noted in TODO.md item 66.
  - Not taken from the look files yet: the engine pills, the small buttons, the combine fill, the arcs of switched-off cards and the idle opacity.
- Planned, not built: the layout
  - The rows and cards in the design's sizes, with the smaller picture and Fold.
  - The Pinned bar with 8 places under the tab row.
  - The chain in two rows, the bigger scope and the taller top band.
  - The wider tile between the sources.
  - The modulation section as tiles with one settings card; Sync, Retrigger and One shot as switches.
  - The tab row, the effects rows, the hint line and the keyboard as drawn; the EG card with EG int.
  - The open panel about 978 pixels high.
- Planned, not built: new things in the panel
  - Copy to B and Copy to A, in the tab row and on each card.
  - Hide pinned, and the empty Pinned places 6 to 8.
  - Layer LFO 1 under that name, with its tile and its Matrix button.
  - Chord on or off.
- Planned, not built: what the engine has to learn first
  - The envelope's Target switch (Cutoff, Pitch, Pitch 2).
  - Wheel on Layer LFO 1.
- Not drawn by the designer yet, so only restyled until he draws them
  - The closed lid, the Matrix, and the menus in the dark look.
  - A place for the parts of today's panel that the design leaves out: Save, Undo and Redo, the Arp light, Own arp, the other layer's box, the Pinned menu with Macros and Defaults, the master chain, the pitch and mod wheels, the LFO 1 of each voice, and on the closed lid Ratchet, Chance, New patterns and the Voices switch.
- Still open: when the two engine controls come; they wait with the sound work.
- Decided by the owner on 2026-12-17 (D566); planned, not built
  - The lid stays, with two fixed views, closed and open; the open view gets the Pinned bar and Hide pinned, as on the board. One view with three on/off buttons was considered and not taken.
  - Every part of today's panel that the board leaves out stays, drawn in the design's style and placed where today's panel has it. The designer can move or drop one with a prototype.
  - The Pinned bar's empty places stay empty, with the plus sign, as on the board.
  - Cards keep today's two arrows and show as many knobs as fit; the board's Fold button is added.
  - The Matrix and the closed lid are only restyled until the designer draws them.
  - Next comes a small release, 0.13.2: the rest of the look, small faults, and Chord on or off. The layout follows as its own release.
  - A card's remove cross already shows only while the pointer is on the card; nothing to build.
- How the layout comes (the owner, 2026-12-17): in three releases, one per builder run
  - 0.14.0: the rows and cards with Fold, the tab row, the Pinned bar with empty places and Hide pinned, the taller open lid.
  - 0.15.0: the top band with the chain in two rows and the bigger scope; the modulation section as tiles with one settings card.
  - 0.16.0: Copy to B and Copy to A, Layer LFO 1 with its Matrix button.
  - Until 0.16.0 the kit's page of the current panel (`kit/panel.html`), the README and the panel's guide lag behind the app; they are brought up to date in 0.16.0. The facts files follow each release.
- Nothing of the planned parts has a date; the owner names each release's list.

## Built before this file existed (D557, D558)

- From the lead and its workers, pushed to `main` without a pull request: the facts (bbe273e), the kit and the template (ece5972), the entry file, the hand-over note and the check (2a69d50), the kit as a release download and the doc lines (e308e01).
- Evidence: the check refused 57 bad test folders and passed a filled-in template; the kit's panel page was looked at in both lid states. Not run on GitHub yet: the check on a pull request, and the zip step of a release.
- Open decisions for the owner
  - None.
- Decided
  - The designer's agent clones the repository and works in it; no zip of the kit (the owner, 2026-12-13). Done in e0aa25e: the zip steps are out of `release.yml`; the entry file says clone, build, push a branch, open the pull request.
  - The guard on version tags stays: only the owner's account creates, moves or deletes tags that start with v (the owner, 2026-12-13).
  - A pull request needs neither a filled-in HANDOVER.md nor pictures made by hand (the owner, 2026-12-13). Done in e0aa25e: both are out of the check, the template and the entry file.
  - Screenshots are built into the kit and made for AI agents. The owner: "Make the prototyping system in such a way that screenshots are very easy and built in" and "actual humans will not click that. This is for AI agents. No clicking." To do: one command that shoots every page, look and state; every state reachable by its address; the same command in the pull request check.
  - A pull request can hold more than a prototype folder; the lead then tells the owner what is in it (the owner, 2026-12-13: "It can hold more information. I just then want to know about it.").
- Decided by the lead, small points
  - Everything lives in `docs/design/prototyping/`; a prototype is one folder `prototypes/<yyyy-mm-dd>-<short-name>/`.
  - The check reads text only; its list of refusals is in README.md under "What a page must not do".
