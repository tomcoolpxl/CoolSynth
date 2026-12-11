# WP22: the polish release, sorted

The release WP18 calls "0.9.6, polish" is 0.9.7 since D475.
Its list: U9 to U15 of WP15, TODO 62's Matrix leftovers and the drag up from a socket, "20.00 kHz", TODO 29's Back, and the Release-build measure of a drag.
This paper sorts every item into three heaps: the user's picks, what is settled here, and what is not for this release.

The drawing: `docs/design/mockups/coolsynth-etched-097-picks.html`, served at http://localhost:47650/CoolSynth/docs/design/mockups/coolsynth-etched-097-picks.html.
One picture per pick: `coolsynth-etched-097-part1.png`, `-part2.png` and `-part3.png` beside it.
Every part is drawn at the panel's true size from the code's measures, in Graphite and Silver.

## The user's picks

### Pick 1: the window's size (U11)

At the design size labels are 9.25 px and values 10 px.
The only way to change the size today is the window's corner.
The question: which sizes does CoolSynth offer, and where does the player choose one?

In all three options:
- the corner still drags to any size, as now;
- the size chosen becomes the size every new window opens at on this computer, as the theme is kept;
- a DAW project keeps its own window size, as now (U4's kept scale);
- a size larger than the screen is fitted to it, as `PanelEditor::fitToDesign` does now; the chosen size comes back on a larger screen.

The open lid is 1082 high at 100 %, so on every screen but 2560 × 1440 at 100 % the screen sets its size, not the choice.

A, recommended: a WINDOW SIZE row in Preferences with caps 75, 100, 125, 150 and 200.
- It sits in the right column under KNOB VALUE ARCS, beside the other computer-wide looks.
- The caps carry numbers without "%", as KEYBOARD SIZE's do; with the sign the five run 50 px past the 317 px column.
- The size in use is lit; a size dragged with the corner lights none.
- The line under it: "In per cent. New windows open at it. Too large here: 200." The last part names the sizes too large for this screen.
- Consequence: two clicks from anywhere; the sizes a player is likely to want and nothing between. 125 and 150 match Windows' own scaling steps.
- Side effects: Preferences grows by one row with its line, 63 + 16 = 79 px, to 560 high, still inside the closed window (614). On 1366 × 768 at 150 % none of the five fits the closed lid (it fits 69 %), so the window is fitted as now.
- Build: small; the row, the kept default, the MCP's names.

B: a menu on the COOLSYNTH logo, 50 to 200 % in steps of 25, "Set 100 % as default", Larger (Ctrl +) and Smaller (Ctrl −).
- Context: the place Serum 2, Vital, Pigments and Hive use; Surge XT's + and − keys. The logo does nothing today.
- Consequence: one click; a size can be tried without changing the default; the finest choice at the small end.
- Side effects: the logo becomes a control that nothing marks; 50 % draws labels at 4.6 px; in a DAW the host may take Ctrl + and Ctrl − first.
- Build: small to medium; the menu, the keys, the default kept apart from this window's size.

C: a value in Preferences, 70 to 200 % in steps of 10, as u-he's plugins.
- Drawn as ‹ 100 % ›, the stepper of OCTAVE ‹ C4 ›; drag and type on the value as on the tempo.
- Consequence: the size that best fills each screen, for example 130 % on 2560 × 1440 at 150 %, where A stops at 125 %.
- Side effects: 14 sizes to step through; sizes between Windows' steps resample the board's kept pictures more often.
- Build: small, as A with a stepper.

What fits where, from the screens drawn in part 1:
- The room is the screen in logical pixels, less the taskbar (48) and the title bar and frame (39, an estimate of the system's, not measured).
- 1366 × 768 at 100 %: closed up to 106 %, open up to 62 %. A's largest is 100, B's 100, C's 100.
- 1920 × 1080 at 100 %: closed up to 150 %, open up to 91 %. A 150, B 150, C 150.
- 2560 × 1440 at 100 %: closed up to 200 %, open up to 125 %. A 200, B 200, C 200.
- 1366 × 768 at 150 %: closed up to 69 %, open up to 39 %. A none, B 50, C none.
- 1920 × 1080 at 150 %: closed up to 100 % (the width), open up to 58 %. A 100, B 100, C 100.
- 2560 × 1440 at 150 %: closed up to 133 %, open up to 80 %. A 125, B 125, C 130.

Sources:
- Serum 2's resizing, the logo's menu and "Set x% as Default": https://xferrecords.com/web-manual/serum-2/resizing-the-ui
- Surge XT's Zoom menu and "Set as default": https://surge-synthesizer.github.io/manual-xt/
- Surge XT's + and − keys, a third-party list: https://defkey.com/surge-xt-qwert-shortcuts
- Vital's logo menu, users' reports: https://forum.vital.audio/t/gui-scaling-resizing-options/1217
- u-he's 70 to 200 % in steps of 10: https://www.sweetwater.com/insync/u-he-updates-everything/
- Diva's size by right-click and its default in Preferences: https://manualmachine.com/uhe/diva/17903499-user-manual
- Hive's logo opens the sizes, a user's report: https://www.kvraudio.com/forum/viewtopic.php?p=8823912
- Pigments' Resize Window, a user's report: https://www.kvraudio.com/forum/viewtopic.php?p=8298039
- Windows 11's smallest type, 12 px: https://learn.microsoft.com/en-us/windows/apps/design/signature-experiences/typography
- macOS's smallest text, 10 pt: https://developer.apple.com/design/human-interface-guidelines/typography
- WCAG 1.4.4, text that can grow to 200 %: https://www.w3.org/WAI/WCAG22/Understanding/resize-text.html
- No minimum font size in WCAG: https://www.section508.gov/develop/fonts-typography

### Pick 2: one "on" colour (U12)

Today a cap's lens lights amber (#ffb067) for on, chosen or open.
A card's lamp lights red (#ff3b28) when its slot plays.
Unlit, both are the same dark red (#5a2a20 on Graphite, #8b6f66 on Silver).
The question: which colour means "on", everywhere?

Settled in all three, drawn the same in every option:
- the Arp box's switch reads ARP with its lens, as the top bar's does, not ON and OFF;
- the sound list's rows lose their unlit lens; a loaded sound keeps its A, B or AB mark, a room holding the sound playing keeps a lit lens;
- on Silver an unlit lamp is darker and a lit one gets a 1 px rim of #2b1d16, so lit stands out from the light cap or card (WCAG 1.4.11);
- Graphite's lit lamps need no rim.

Today on Silver, measured on the page:
- a lit amber lens is 1.26 to 1 against its cap and 2.55 against its unlit self;
- a lit red lamp is 2.79 against its card and 1.29 against its unlit self.

A, recommended: amber everywhere, the lens's colour on the cards' lamps too.
- Lit #ffb067 with its 30 % halo; unlit #4d3a26 on Graphite, #3e3128 on Silver, a dark amber-brown; Silver's rim #2b1d16.
- Context: amber is already the panel's "on" in caps, menus, lists and the keys group. Hardware standards keep red for a fault (IEC 60073, as makers summarise it).
- Consequence: one rule, lit means on. Lit against unlit is 5.98 to 1 on Graphite and 6.96 on Silver, and stays 5.51 or more for protanopia, deuteranopia and tritanopia.
- Side effects: a card's lit lamp sits beside its orange G tag, two warm colours a few pixels apart; the lamp is round with a halo, the tag a box.
- Build: small; three Skin values and the rim.

B: red everywhere, the card lamp's colour on every lens.
- Lit #ff3b28; unlit #5a2a20 on Graphite (as now), #3a2a26 on Silver; Silver's rim #2b1d16.
- Context: red is the classic LED of older hardware.
- Consequence: one rule, as A.
- Side effects: red already means danger on the panel (the meter's clip, NO AUDIO, the CPU reading at 90 %). For a protanope lit against unlit is 2.47 on Graphite and 2.67 on Silver, under 3 to 1, as Okabe and Ito warn of dark reds. A lit red lens on a Graphite cap is 2.03 to 1 for a protanope.
- Build: small.

C: two colours kept, red for a slot that plays, amber for every other on; the hint line says which.
- Unlit as B on Silver; the rim as B.
- Context: WP15's "not taken"; the least change.
- Consequence: the hint line names the meaning, "lamp: slot on, click: off".
- Side effects: the two lit colours are 1.97 to 1 apart, 1.74 for a deuteranope; the meaning rests on words, which WCAG 1.4.1 allows but a glance does not use. The red lamp keeps B's protanope figures (2.47 Graphite).
- Build: smallest.

Sources:
- WCAG 1.4.11, 3 to 1 for what shows a state: https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html
- WCAG 1.4.1, colour never the only means: https://www.w3.org/WAI/WCAG22/Understanding/use-of-color.html
- Okabe and Ito, colour-blind design: https://jfly.uni-koeln.de/color/
- IEC 60073's colour meanings, a maker's summary: https://viox.com/iec-60073-color-code-push-button-indicator/
- Colour by function on hardware: https://userguides.novationmusic.com/hc/en-gb/articles/25494476280850-Circuit-Tracks-hardware-overview and https://cdn.roland.com/assets/media/pdf/7X7-TR8_OM.pdf
- Colour vision simulated with the matrices of Machado, Oliveira and Fernandes (2009) at full severity, in linear light.

### Pick 3: how faint an idle knob may be (U14)

A knob that does nothing at the moment is drawn whole at 40 % and still turns.
Examples: the arp's knobs while the arp is off, Pulses to Rotation while Rhythm is Straight, an off slot's knobs, Glide on an empty layer.
At 40 % a name reads 3.24 to 1 on Graphite's plate and 2.45 on Silver's; a value 2.34 and 1.95.
WCAG asks 4.5 to 1 of text that still works; only inactive controls are exempt, and an idle knob still turns.
The question: how faint may it be?

In all three:
- the hint line keeps " · idle: " and its reason, as now;
- the knob still turns, so an arp can be set before it is switched on;
- one rule for every idle knob: the Arp box, cards, an off slot's knobs, the Always knobs.

A, recommended: the knob pale, its name and value in the panel's dim ink.
- The body, ticks, band and pointer at 40 % as now; name and value at full strength in `dim`, the colour of SETS BOTH LAYERS and 10 MORE.
- Consequence: 5.46 to 1 on Graphite, 7.46 on Silver; two signs of idle, the pale knob and the quieter words.
- Side effects: on Silver `dim` (#41464d) and the ink (#16181b) are close, so there the pale knob carries most of it; a value loses its amber while idle.
- Build: small; one colour where the idle words are drawn.

B: the knob pale, its name and value at full strength, as an active knob's.
- Context: WP15's repair; D467 did the same for FREE, whose 40 % read 3.14 and 2.30.
- Consequence: names 13.43 on Graphite, 13.95 on Silver; values 7.86 and 6.77.
- Side effects: only the knob says idle; the words alone do not.
- Build: smallest.

C: everything at 85 %, one opacity.
- Silver's amber values need 82 % to reach 4.5 to 1 (75 % gives 3.95); 85 % gives 4.91.
- Consequence: names 10.00 on Graphite, 9.42 on Silver; values 6.03 and 4.91.
- Side effects: idle hardly shows; at 85 % a knob is hard to tell from an active one, on Graphite most.
- Build: smallest.

Sources:
- WCAG 1.4.3, 4.5 to 1 and the exemption for inactive components: https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html
- D467 and REVISIT.md's line on idle knobs at 40 %.

## Settled here

U9, velocity by click height: the hint on the keys reads "Keys · click: play · lower on the key is louder".
- Source: JUCE sets velocity from the click's height on the key, https://raw.githubusercontent.com/juce-framework/JUCE/master/modules/juce_audio_utils/gui/juce_KeyboardComponentBase.cpp; GarageBand words it the same way, https://help.apple.com/garageband/mac/10.1.5/en.lproj/gbndd5278cd1.html
- Not taken: a fixed velocity (loses the feature), a velocity knob (a new control).

U10, help: MANUAL in Preferences' head opens `docs/interface-v3.md` on GitHub at the release's tag; F1 on a pointed control opens its section by heading anchor.
- Source: Surge XT's F1 and "?" in the right-click menu, https://surge-synthesizer.github.io/manual-xt/; GitHub's section links, https://docs.github.com/en/get-started/writing-on-github/getting-started-with-writing-and-formatting-on-github/basic-writing-and-formatting-syntax#section-links
- In a DAW the host may take F1; MANUAL still works there.
- Not taken: a manual inside the app (a new part), a first-run tour (see the third heap).

U13, the glass: keep the single click; the hint line says the lid opens and the window grows by 466 px.
- FREE and the tempo well were settled by E16, D467 and 0.9.5.
- The room line and the voices are not drawn as controls, so nothing changes there.
- The CPU reading keeps its click, with words on the hint line.
- Not taken: a second click to confirm (slower for everyone, every time).

U15, hover against notices: words under the pointer win while it moves; a notice comes back afterwards with its remaining time.
- The open Arp box keeps its foot at 518: its top moves from 334 to 320, 14 px higher, and it no longer covers the hint line (334 + 198 = 532 today, 13 to 14 px over).
- The builder checks that nothing of the Always knobs lies under y 320.
- Not taken: a shorter open box (loses a row), notices in a second line (a new part).

The Matrix (TODO 62): no real fork is left, so it is settled.
- Long names are cut with an ellipsis before x 207, the whole name on the hint line.
- Rows go from 40 to 44 so an upper knob's number clears the lower knob's ticks by about 7 px.
- A drag up from an empty socket adds the route and turns its amount in one move, one undo step.

"20.00 kHz" at the screen's edge: values from 10 kHz up show one decimal, "20.0 kHz", as the hint line does.

TODO 29: Back as the last item of the knob and slot menus, per D235.

The drag's frame time: measured on the Release build the "Sound runs" workflow already makes, not a local Release build, since the rule is Debug builds only.

## Not for this release

- REVISIT.md's "look again" lines: the user's next hand try, as WP18 says.
- K15 and K16: the confusion release.
- A first-run tour: not taken; MANUAL and F1 cover it.
- A larger type at 100 %: a new layout; the window size of pick 1 is the answer for now.
- The CPU colours under 4.5 to 1 and the cut room line: TODO 62's track.
- The MiniLab's Tap button, MIDI clock and a per-sound tempo flag: later items, already parked.

## The check

`window.__test()` on the page returns ok with no fails, at 1:1 and at 1 / devicePixelRatio (1.87 in the Browser pane).
It reads every word against the colour under it in both looks, checks words and parts for overlap, and checks every lamp.

New words, lowest contrast:
- Graphite 5.46 (the says line, the menu's head and keys, A's idle names and values); Silver 4.91 (C's idle values), 7.46 for A.

Offsets, in design pixels:
- WINDOW SIZE's label 0.00 from THEME's left, 58.00 under KNOB VALUE ARCS (42 + 16).
- Its caps 16.00 under the label, as THEME's; their words' baseline 16.00 into the row, as THEME's; its line 46.00 under the label, MULTICORE's 45.99.
- A's caps end 14.01 before the column's end; C's stepper 195.00.
- The logo's menu: left 0.00 from the logo's, top at 40 (the bar's foot 36 and 4), rows 22 apart, 190 wide.
- Lamps: every lamp's middle 0.00 from its part's middle, 0.00 to 0.50 from its word's.
- The Arp box: the seven names' baselines spread 0.00, values' 0.00, knob middles' 0.00; idle and active names 0.00 apart; the head's words 0.75.

Lamps, lit against unlit, normal / protan / deutan / tritan:
- Today Graphite, red lamp 3.31 / 2.47 / 3.78 / 2.98; amber lens 6.52 / 6.37 / 6.60 / 6.00.
- Today Silver, red lamp 1.29 / 1.09 / 1.52 / 1.17; amber lens 2.55 / 2.38 / 2.66 / 2.35.
- A Graphite 5.98 / 5.53 / 6.25 / 5.51; A Silver 6.96 / 6.34 / 7.35 / 6.40, its rim 9.04 against the plate.
- B Graphite 3.31 / 2.47 / 3.78 / 2.98; B Silver 3.84 / 2.67 / 4.57 / 3.46.
- C Graphite: the red lamp as B, the amber lens as today; C Silver: the red lamp as B Silver, the amber lens 7.57.

What could not be checked:
- The title bar and frame of the app's window (39 px here) are an estimate, not a measure.
- The full size lists of Serum 2, Pigments and Vital, and whether any keeps a size per project.
- How Pigments, Surge XT and Vital word velocity by click height.
- Which hosts take F1 or Ctrl + and Ctrl −.
- A hardware source for "one on-colour".
- The pictures are the browser's drawing of the kit, not the app's; the builder measures the app on its panel snapshots.
